// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// From tanmatsu-unbroken's main/panel.c. The wrap of the driver's callbacks is
// tanmatsu-port-kit's tpk_panel_refresh.c. Below chip revision 3, which the
// badge builds for, on_refresh_done comes from the DMA interrupt that starts
// the next refresh with the buffer that was chosen last.

#include "sx_panel.h"

#include <stdatomic.h>

#include "bsp/display.h"
#include "esp_attr.h"
#include "esp_cache.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char TAG[] = "sx-panel";

#define BUFFERS 3

esp_err_t __real_esp_lcd_dpi_panel_register_event_callbacks(esp_lcd_panel_handle_t                     panel,
                                                            const esp_lcd_dpi_panel_event_callbacks_t* cbs,
                                                            void*                                      ctx);

// Read in the interrupt: in internal RAM.
static DRAM_ATTR esp_lcd_dpi_panel_color_trans_done_cb_t bsp_done;
static DRAM_ATTR esp_lcd_dpi_panel_refresh_done_cb_t     bsp_refresh;
static DRAM_ATTR void*                                   bsp_ctx;
static DRAM_ATTR SemaphoreHandle_t                       tick;
static DRAM_ATTR volatile uint32_t                       count;
static DRAM_ATTR volatile int64_t                        count_at;
static DRAM_ATTR volatile int                            chosen, scanned;  // buffers

static StaticSemaphore_t tick_buffer;
static uint16_t*         fb[BUFFERS];
static uint32_t          period_us = 16700, shown;
static atomic_uint       wait_us, sync_us;
static bool              active;

static IRAM_ATTR bool on_done(esp_lcd_panel_handle_t panel, esp_lcd_dpi_panel_event_data_t* e, void* ctx) {
    (void)ctx;
    return bsp_done != NULL && bsp_done(panel, e, bsp_ctx);
}

static IRAM_ATTR bool on_refresh(esp_lcd_panel_handle_t panel, esp_lcd_dpi_panel_event_data_t* e, void* ctx) {
    (void)ctx;
    const bool yield = bsp_refresh != NULL && bsp_refresh(panel, e, bsp_ctx);
    BaseType_t woken = pdFALSE;
    count_at         = esp_timer_get_time();
    count            = count + 1;
    scanned          = chosen;
    xSemaphoreGiveFromISR(tick, &woken);
    return yield || woken == pdTRUE;
}

// The driver has one set of callbacks, and the BSP holds it: its registration
// comes through here (-Wl,--wrap in CMakeLists.txt).
esp_err_t __wrap_esp_lcd_dpi_panel_register_event_callbacks(esp_lcd_panel_handle_t                     panel,
                                                            const esp_lcd_dpi_panel_event_callbacks_t* cbs,
                                                            void*                                      ctx) {
    if (tick == NULL) {
        tick = xSemaphoreCreateBinaryStatic(&tick_buffer);
    }
    bsp_done    = cbs != NULL ? cbs->on_color_trans_done : NULL;
    bsp_refresh = cbs != NULL ? cbs->on_refresh_done : NULL;
    bsp_ctx     = ctx;
    const esp_lcd_dpi_panel_event_callbacks_t ours = {.on_color_trans_done = on_done, .on_refresh_done = on_refresh};
    const esp_err_t err = __real_esp_lcd_dpi_panel_register_event_callbacks(panel, &ours, NULL);
    active              = err == ESP_OK;
    if (!active) {
        ESP_LOGE(TAG, "No refresh signal: %s", esp_err_to_name(err));
        return __real_esp_lcd_dpi_panel_register_event_callbacks(panel, cbs, ctx);
    }
    return ESP_OK;
}

static void read_count(uint32_t* number, int64_t* at) {
    do {
        *number = count;
        *at     = count_at;
    } while (*number != count);
}

bool sx_panel_init(void) {
    esp_lcd_panel_handle_t     panel = NULL;
    size_t                     w = 0, h = 0;
    bsp_display_color_format_t format = 0;
    bsp_display_endianness_t   endian = BSP_DISPLAY_ENDIAN_LITTLE;
    if (!active || bsp_display_get_parameters(&w, &h, &format, &endian) != ESP_OK || w != SX_PANEL_W ||
        h != SX_PANEL_H || format != BSP_DISPLAY_COLOR_FORMAT_16_565RGB || bsp_display_get_panel(&panel) != ESP_OK ||
        esp_lcd_dpi_panel_get_frame_buffer(panel, BUFFERS, (void**)&fb[0], (void**)&fb[1], (void**)&fb[2]) != ESP_OK) {
        return false;
    }
    // The period, over eight whole refreshes.
    uint32_t first, last;
    int64_t  from, to;
    read_count(&first, &from);
    const int64_t start = esp_timer_get_time();
    while (count - first < 9) {
        if (esp_timer_get_time() - start > 1000000) {
            return false;
        }
        vTaskDelay(1);
        if (count - first == 1) {
            read_count(&last, &from);  // `first` may be from before the start
        }
    }
    read_count(&last, &to);
    period_us = (uint32_t)((to - from) / (int64_t)(last - first - 1));
    ESP_LOGI(TAG, "%d buffers, a refresh every %u us", BUFFERS, (unsigned)period_us);
    return true;
}

uint16_t* sx_panel_free(void) {
    for (int tries = 0; tries < 50; tries++) {
        for (int i = 0; i < BUFFERS; i++) {
            if (i != chosen && i != scanned) {
                return fb[i];
            }
        }
        xSemaphoreTake(tick, pdMS_TO_TICKS(40));
    }
    return fb[(chosen + 1) % BUFFERS];
}

void sx_panel_settle(uint32_t ms) {
    const int64_t until = esp_timer_get_time() + (int64_t)ms * 1000;
    while (scanned != chosen && esp_timer_get_time() < until) {
        xSemaphoreTake(tick, pdMS_TO_TICKS(20));
    }
}

void sx_panel_show(uint16_t* buffer) {
    int i = 0;
    while (i < BUFFERS - 1 && fb[i] != buffer) {
        i++;
    }
    const int64_t start = esp_timer_get_time();
    esp_cache_msync(buffer, SX_PANEL_W * SX_PANEL_H * sizeof(*buffer), ESP_CACHE_MSYNC_FLAG_DIR_C2M);
    const int64_t synced = esp_timer_get_time();
    sx_panel_settle(200);
    atomic_fetch_add(&sync_us, (unsigned)(synced - start));
    atomic_fetch_add(&wait_us, (unsigned)(esp_timer_get_time() - synced));
    // One line: the cache is written back already, the rest is the flip.
    bsp_display_blit(0, 0, SX_PANEL_W, 1, buffer);
    chosen = i;
    shown++;
}

void sx_panel_stats(sx_panel_stats_t* out) {
    *out = (sx_panel_stats_t){.shown     = shown,
                              .refreshes = count,
                              .period_us = period_us,
                              .wait_us   = atomic_exchange(&wait_us, 0),
                              .sync_us   = atomic_exchange(&sync_us, 0)};
}
