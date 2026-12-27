// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The badge below sx_platform.h, and the game's start and end. After
// tanmatsu-titus' platform file.

#include "sx_tanmatsu.h"

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "badge_hid_host.h"
#include "bsp/audio.h"
#include "bsp/device.h"
#include "bsp/input.h"
#include "bsp/power.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include "sx_app.h"
#include "sx_image.h"
#include "sx_input.h"
#include "sx_panel.h"
#include "sx_platform.h"
#include "sx_script.h"
#include "sx_stats.h"
#include "sx_text.h"
#include "tpk_audio.h"
#include "tpk_crashlog.h"
#include "tpk_heartbeat.h"
#include "tpk_profiler.h"
#include "tpk_sdlog.h"

_Static_assert(TPK_AUDIO_SAMPLE_RATE == SXP_AUDIO_RATE, "set CONFIG_TPK_AUDIO_SAMPLE_RATE");

static const char TAG[] = "supertux";

#define GAME_STACK       (96 * 1024)  // the engine reads its files by recursion
#define LOADER_STACK     (32 * 1024)
#define LEAVE_TIMEOUT_MS 3000  // how long the game gets to stop after the power button

static TaskHandle_t      game_handle, leave_handle, worker_handle;
static SemaphoreHandle_t audio_mutex, file_mutex, worker_done;
static atomic_bool       quit_asked;
static bool              display_ready, scripted;
static int               shots;

static struct {
    const uint16_t* pixels;
    int             w;
} on_screen;

static void __attribute__((noreturn)) quit_to_launcher(void) {
    // The game that ends and the power button can both get here.
    static atomic_flag quitting = ATOMIC_FLAG_INIT;
    if (atomic_flag_test_and_set(&quitting)) {
        for (;;) {
            vTaskDelay(portMAX_DELAY);
        }
    }
    tpk_crashlog_pause(true);
    ESP_LOGI(TAG, "Quitting to the launcher");
    tpk_heartbeat_quit();
#ifndef SX_RELEASE
    tpk_profiler_stop(SX_DIR "/profile.bin");
#endif
    // Nothing may keep running that could hold the badge on a blank screen:
    // the sound, the last picture, USB.
    tpk_audio_stop();
    if (display_ready) {
        sx_panel_settle(500);
    }
    sx_input_stop();
    if (badge_hid_deinit() == ESP_OK) {
        bsp_power_set_usb_host_boost_enabled(false);
    }
    tpk_sdlog_flush();
    tpk_sdlog_stop();
    bsp_device_restart_to_launcher();
    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}

// The port's own screens

bool sx_tanmatsu_display(void) {
    display_ready = sx_panel_init();
    return display_ready;
}

void sx_tanmatsu_text(const char* message, const char* footer) {
    if (display_ready) {
        uint16_t* p = sxp_picture(SXP_MAX_W);
        sx_text_screen(p, message, footer);
        sxp_present(p, SXP_MAX_W);
        sx_panel_settle(500);
    }
}

void sx_tanmatsu_fatal(const char* message) {
    ESP_LOGE(TAG, "%s", message);
    tpk_heartbeat_note("%s", message);
    tpk_crashlog_pause(true);
    tpk_audio_stop();
    sx_input_stop();
    tpk_sdlog_flush();
    sx_tanmatsu_text(message, "Press any key to return to the launcher");
    QueueHandle_t queue = NULL;
    if (!scripted && bsp_input_get_queue(&queue) == ESP_OK) {
        // A key that was down when the game stopped is released about now:
        // that is not an answer.
        vTaskDelay(pdMS_TO_TICKS(500));
        xQueueReset(queue);
        bsp_input_event_t event;
        while (xQueueReceive(queue, &event, portMAX_DELAY) == pdTRUE) {
            if ((event.type == INPUT_EVENT_TYPE_SCANCODE &&
                 (event.args_scancode.scancode & BSP_INPUT_SCANCODE_RELEASE_MODIFIER) == 0) ||
                (event.type == INPUT_EVENT_TYPE_ACTION && event.args_action.state)) {
                break;
            }
        }
    }
    quit_to_launcher();
}

void sxp_exit(const char* why) {
    if (why == NULL) {
        quit_to_launcher();
    }
    char text[400];
    snprintf(text, sizeof(text), "The game stopped:\n%.300s", why);
    sx_tanmatsu_fatal(text);
}

// Tasks

// A failed allocation is logged at once, at most 5 lines a second.
static void alloc_failed(size_t size, uint32_t caps, const char* function) {
    static int64_t window_us;
    static int     lines;
    const int64_t  now = esp_timer_get_time();
    if (now - window_us > 1000000) {
        window_us = now;
        lines     = 0;
    }
    if (++lines <= 5) {
        ESP_LOGW(TAG, "Allocation of %u bytes (caps 0x%x) failed in %s; internal %u free, PSRAM %u free", (unsigned)size,
                 (unsigned)caps, function ? function : "?", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    }
}

static void game_task(void* arg) {
    (void)arg;
    sx_run();
}

// Two cores draw: this task, on core 1, and the game's. Each takes the next
// strip that is not taken.
static void (*job)(int number, int worker);
static atomic_int job_next;
static int        job_count;

static void work(int worker) {
    for (int i; (i = atomic_fetch_add(&job_next, 1)) < job_count;) {
        job(i, worker);
    }
}

static void worker_task(void* arg) {
    (void)arg;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        work(1);
        xSemaphoreGive(worker_done);
    }
}

void sxp_parallel(void (*fn)(int number, int worker), int count) {
    job       = fn;
    job_count = count;
    atomic_store(&job_next, 0);
    if (worker_handle != NULL) {
        xTaskNotifyGive(worker_handle);
    }
    work(0);
    if (worker_handle != NULL) {
        xSemaphoreTake(worker_done, portMAX_DELAY);
    }
}

static void background_task(void* fn) {
    ((void (*)(void))fn)();
    vTaskDeleteWithCaps(NULL);
}

void sxp_background(void (*fn)(void)) {
    if (xTaskCreatePinnedToCoreWithCaps(background_task, "sx-loader", LOADER_STACK, (void*)fn, 3, NULL, 1,
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        fn();
    }
}

// The port's part of the heartbeat line: where the time goes.
static void extra(char* text, size_t size) {
    static int64_t  last_us;
    static uint32_t last_idle[2], last_total;
    sx_stats_t      s;
    sx_take_stats(&s);
    const int64_t  now = esp_timer_get_time();
    const uint32_t ms  = (uint32_t)((now - last_us) / 1000), n = s.frames > 0 ? s.frames : 1;
    last_us            = now;
    int idle[2]        = {-1, -1};
#if CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS
    const uint32_t total = (uint32_t)portGET_RUN_TIME_COUNTER_VALUE();
    for (int c = 0; c < 2; c++) {
        const uint32_t v = (uint32_t)ulTaskGetIdleRunTimeCounterForCore(c);
        if (total != last_total) {
            idle[c] = (int)(100ull * (v - last_idle[c]) / (total - last_total));
        }
        last_idle[c] = v;
    }
    last_total = total;
#endif
    static uint32_t  last_shown, last_refreshes;
    sx_panel_stats_t d;
    sx_panel_stats(&d);
    const uint32_t panel_shown = d.shown - last_shown, refreshes = d.refreshes - last_refreshes;
    last_shown                 = d.shown;
    last_refreshes             = d.refreshes;
    sx_image_stats_t i;
    sx_image_stats(&i);
    snprintf(text, size,
             "the panel: %u pictures in %u refreshes of %u us; a picture: game %u us, drawing %u us (longest %u), cache %u us, wait %u us, %u things; sound %u ms/s, worst "
             "block %u us, %u frames/s, peak %u; idle %d%% %d%%; sprites %u KB",
             (unsigned)panel_shown, (unsigned)refreshes, (unsigned)d.period_us, (unsigned)(s.game_us / n),
             (unsigned)(s.render_us / n), (unsigned)s.render_max,
             (unsigned)(d.sync_us / n), (unsigned)(d.wait_us / n), (unsigned)(s.commands / n), (unsigned)(ms ? s.mix_us / ms : 0),
             (unsigned)s.mix_worst, (unsigned)(ms ? s.mix_frames * 1000ull / ms : 0), (unsigned)s.mix_peak, idle[0],
             idle[1], (unsigned)(i.bytes / 1024));
}

// The power button. The game gets a quit request, saves and ends. A game that
// loads or hangs does not: a second press, or some seconds, and this task
// ends it.
static void leave_task(void* arg) {
    (void)arg;
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(LEAVE_TIMEOUT_MS));
    ESP_LOGW(TAG, "The game did not stop by itself");
    quit_to_launcher();
}

void sx_tanmatsu_leave(void) {
    if (leave_handle != NULL) {
        xTaskNotifyGive(leave_handle);
        return;
    }
    ESP_LOGI(TAG, "Power button: leaving");
    atomic_store(&quit_asked, true);
    // 8 KB: the quit flushes files and stops USB on this stack.
    if (xTaskCreatePinnedToCore(leave_task, "sx-leave", 8192, NULL, 7, &leave_handle, 1) != pdPASS) {
        leave_handle = NULL;
    }
}

void sx_tanmatsu_start(void) {
#if CONFIG_PM_ENABLE
    // The sdkconfig turns on frequency scaling. The game wants full speed.
    static esp_pm_lock_handle_t pm_lock;
    if (esp_pm_lock_create(ESP_PM_CPU_FREQ_MAX, 0, "supertux", &pm_lock) == ESP_OK) {
        esp_pm_lock_acquire(pm_lock);
    }
#endif
    heap_caps_register_failed_alloc_callback(alloc_failed);
    audio_mutex = xSemaphoreCreateRecursiveMutex();
    file_mutex  = xSemaphoreCreateRecursiveMutex();
    worker_done = xSemaphoreCreateBinary();
    if (xTaskCreatePinnedToCore(worker_task, "sx-draw", 4096, NULL, 5, &worker_handle, 1) != pdPASS) {
        worker_handle = NULL;
    }

    // script.txt is input for a run with nobody there. In every build, so
    // that the release build can be tested as it is. Such a run keeps a
    // record on the card: the release build has no log.
    scripted = sx_script_load(SX_DIR "/script.txt");
    tpk_heartbeat_set_extra(extra);
    if (scripted) {
        ESP_LOGW(TAG, "Input from " SX_DIR "/script.txt");
        tpk_heartbeat_record(SX_RECORD);
    }
    sx_input_start();

    if (xTaskCreatePinnedToCoreWithCaps(game_task, "sx-game", GAME_STACK, NULL, 5, &game_handle, 0,
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        sxp_exit("Not enough memory to start the game");
    }
    tpk_heartbeat_watch_stack(game_handle);
#ifndef SX_RELEASE
    tpk_heartbeat_start(5);
    // The last minute before the quit, for port-kit/tools/profile_report.py.
    tpk_profiler_start(game_handle, 0);
#endif
    tpk_crashlog_watch();
}

// sx_platform.h

uint16_t* sxp_picture(int w) {
    // A narrow picture lies in the middle, with black beside it.
    static struct {
        uint16_t* buffer;
        int       w;
    } sides[3];
    uint16_t* p = sx_panel_free();
    int       i = 0;
    while (i < 2 && sides[i].buffer != NULL && sides[i].buffer != p) {
        i++;
    }
    if (sides[i].buffer != p || sides[i].w != w) {
        memset(p, 0, SX_PANEL_W * SX_PANEL_H * sizeof(*p));
        sides[i].buffer = p;
        sides[i].w      = w;
    }
    return p + (SXP_MAX_W - w) / 2 * SX_PANEL_W;
}

void sxp_present(uint16_t* picture, int w) {
    sx_panel_show(picture - (SXP_MAX_W - w) / 2 * SX_PANEL_W);
    tpk_heartbeat_frame();
    tpk_crashlog_progress();
    on_screen.pixels = picture;
    on_screen.w      = w;
}

uint32_t sxp_pace_us(void) {
    return 0;
}

void* sxp_fast_memory(size_t bytes) {
    void* p = heap_caps_aligned_alloc(128, bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (p == NULL) {
        ESP_LOGW(TAG, "No internal RAM for a strip of %u bytes", (unsigned)bytes);
    }
    return p;
}

// The file that tpk_display_dump() of the port kit writes, for its
// tools/shot2png.py: "width height", then the lines as the player sees them.
static bool write_shot(const char* name) {
    FILE* f = fopen(name, "wb");
    if (f == NULL) {
        return false;
    }
    bool ok = fprintf(f, "%d %d\n", on_screen.w, SXP_MAX_H) > 0;
    for (int y = 0; y < SXP_MAX_H && ok; y++) {
        uint16_t line[SXP_MAX_W];
        for (int x = 0; x < on_screen.w; x++) {
            line[x] = on_screen.pixels[x * SX_PANEL_W + SX_PANEL_W - 1 - y];
        }
        ok = fwrite(line, sizeof(line[0]), (size_t)on_screen.w, f) == (size_t)on_screen.w;
    }
    return fclose(f) == 0 && ok;
}

static void take_shot(void) {
    if (on_screen.pixels == NULL) {
        return;
    }
    char name[80];
    snprintf(name, sizeof(name), SX_DIR "/shot%03d.raw", shots++);
    // Not inside the log call: a release build compiles that out.
    const bool ok = write_shot(name);
    ESP_LOGI(TAG, "script: %s %s", name, ok ? "written" : "NOT written");
    tpk_heartbeat_note("%s %s", name, ok ? "written" : "NOT written");
}

uint32_t sxp_ticks_ms(void) {
    return (uint32_t)(esp_timer_get_time() / 1000);
}

uint32_t sxp_micros(void) {
    return (uint32_t)esp_timer_get_time();
}

void sxp_delay_ms(uint32_t ms) {
    vTaskDelay(pdMS_TO_TICKS(ms));
}

bool sxp_poll(sxp_event_t* ev) {
    tpk_crashlog_progress();
    if (atomic_exchange(&quit_asked, false)) {
        *ev = (sxp_event_t){.type = SXP_QUIT};
        return true;
    }
    if (scripted) {
        const bool any = sx_script_poll(sxp_ticks_ms(), ev);
        if (sx_script_take_shot()) {
            take_shot();
        }
        if (any) {
            return true;
        }
        if (sx_script_ended()) {
            tpk_heartbeat_note("the script's end");
            quit_to_launcher();
        }
    }
    return sx_input_poll(ev);
}

// The sound

static sxp_audio_fill_t fill_fn;
static bool             audio_runs;
static atomic_int       volume_now;

#ifdef SX_SILENT
#define SILENT 1  // a build for the night: the mixer runs, nothing sounds
#else
#define SILENT 0
#endif

static void fill(int16_t* samples, int frames) {
    fill_fn(samples, frames);
    // Volume 0 is silence, not "very soft".
    if (SILENT || atomic_load(&volume_now) == 0) {
        memset(samples, 0, (size_t)frames * 2 * sizeof(*samples));
    }
}

static void set_amplifier(void) {
    bsp_audio_set_amplifier(!SILENT && atomic_load(&volume_now) > 0);
}

bool sxp_audio_start(sxp_audio_fill_t fn) {
    fill_fn = fn;
    tpk_audio_set_volume(SILENT ? 0 : atomic_load(&volume_now));
    audio_runs = tpk_audio_start(fill) == ESP_OK;
    if (audio_runs) {
        set_amplifier();  // tpk_audio_start() has switched it on
    }
    return audio_runs;
}

void sxp_audio_volume(int percent) {
    atomic_store(&volume_now, percent);
    if (audio_runs) {
        tpk_audio_set_volume(SILENT ? 0 : percent);
        set_amplifier();
    }
}

void sxp_audio_lock(void) {
    xSemaphoreTakeRecursive(audio_mutex, portMAX_DELAY);
}

void sxp_audio_unlock(void) {
    xSemaphoreGiveRecursive(audio_mutex);
}

// The pack is opened before the tasks and their locks are there.
void sxp_file_lock(void) {
    if (file_mutex != NULL) {
        xSemaphoreTakeRecursive(file_mutex, portMAX_DELAY);
    }
}

void sxp_file_unlock(void) {
    if (file_mutex != NULL) {
        xSemaphoreGiveRecursive(file_mutex);
    }
}

void sxp_log(bool error, const char* line) {
    if (error) {
        ESP_LOGW("game", "%s", line);
        tpk_heartbeat_note("%s", line);
    } else {
        ESP_LOGI("game", "%s", line);
    }
}

const char* sxp_save_dir(void) {
    return SX_DIR;
}
