// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// SuperTux for the Tanmatsu: brings up the badge, reports a crash of the
// previous run, finds the game's data and hands over to the game
// (components/supertux). From tanmatsu-titus' main.c.
//
// The order is the port kit's (examples/minimal/main/main.c): the crash
// record first, then the SD log, the build stamp and the report. A run after
// a crash only reports it and goes back to the launcher.

#include <stdio.h>
#include <sys/stat.h>

#include "bsp/device.h"
#include "bsp/display.h"
#include "bsp/storage.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hal/wdt_hal.h"
#include "nvs_flash.h"
#include "sx_files.h"
#include "sx_tanmatsu.h"
#include "tpk_crashlog.h"
#include "tpk_heartbeat.h"
#include "tpk_sdlog.h"

static const char TAG[] = "main";

// The BSP owns the SD card. A card that was busy in the launcher a moment ago
// can need a second try.
static esp_err_t mount_sd_card(void) {
    esp_err_t err = ESP_FAIL;
    for (int attempt = 0; attempt < 3; attempt++) {
        err = bsp_storage_mount(BSP_STORAGE_TYPE_SDCARD, SX_SD);
        if (err == ESP_OK) {
            return ESP_OK;
        }
        ESP_LOGW(TAG, "SD mount attempt %d failed: %s", attempt + 1, esp_err_to_name(err));
        vTaskDelay(pdMS_TO_TICKS(300));
    }
    return err;
}

// The bootloader starts the RTC watchdog with 9 s, and ESP-IDF switches it off
// before app_main(). In one build of this app that had no effect: the enable
// bit stayed on and the badge started again every 11 s (NOTES.md). So look at
// the bit, and repeat. Returns how often it took; 0 is the normal case.
static int stop_boot_watchdog(void) {
    wdt_hal_context_t rtc = RWDT_HAL_CONTEXT_DEFAULT();
    int               tries = 0;
    while (wdt_hal_is_enabled(&rtc) && tries < 1000) {
        wdt_hal_write_protect_disable(&rtc);
        wdt_hal_disable(&rtc);
        esp_rom_delay_us(20);
        wdt_hal_write_protect_enable(&rtc);
        esp_rom_delay_us(20);
        tries++;
    }
    return tries;
}

void app_main(void) {
    const int watchdog = stop_boot_watchdog();
    const bool crashed = tpk_crashlog_pending();

    // Never erase NVS here: the launcher's settings (WiFi) live in it.
    nvs_flash_init();

    const bsp_configuration_t bsp_configuration = {
        .display =
            {
                .requested_color_format = BSP_DISPLAY_COLOR_FORMAT_16_565RGB,
                .num_fbs                = 3,  // on screen, next, and the one that is drawn (sx_panel.c)
            },
    };
    esp_err_t res = bsp_device_initialize(&bsp_configuration);
    if (res != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize the BSP: %s", esp_err_to_name(res));
        bsp_device_restart_to_launcher();
        return;
    }

    const bool card = mount_sd_card() == ESP_OK;
    if (card) {
        mkdir(SX_DIR, 0777);
#ifndef SX_RELEASE
        // No serial console on the Tanmatsu: the log goes to the card.
        tpk_sdlog_start(SX_DIR "/log.txt", SX_DIR "/log.old.txt");
#endif
    }
    esp_log_level_set("BADGE_HID_HOST", ESP_LOG_WARN);

    // The build stamp changes at every link: it names the build of this log.
    const esp_app_desc_t* app = esp_app_get_description();
    char                  elf[17];
    esp_app_get_elf_sha256(elf, sizeof(elf));
    ESP_LOGI(TAG, "SuperTux for Tanmatsu %s, ELF %s", app->version, elf);

    // A crash early in start-up must not take its own report with it.
    tpk_crashlog_report();
    tpk_crashlog_report_stall();
    tpk_sdlog_flush();
    if (crashed) {
        // For a test with nobody there: does nothing without a record.
        tpk_heartbeat_note_crash(SX_RECORD);
        // This run only reports the crash of the previous one.
        tpk_sdlog_stop();
        bsp_device_restart_to_launcher();
        return;
    }

    if (!sx_tanmatsu_display()) {
        ESP_LOGE(TAG, "The display did not start");
        tpk_sdlog_stop();
        bsp_device_restart_to_launcher();
        return;
    }
    if (!card) {
        sx_tanmatsu_fatal("No SD card found.\n\nThe game keeps its data and your saves on it.");
    }
    sx_tanmatsu_text("Loading...", "Power button: save and leave the game");
    // The app repository puts the data next to the app; by hand it goes with
    // the saves.
    if (!sx_pack_open(SX_SD "/apps/" SX_SLUG "/supertux.zip") && !sx_pack_open(SX_DIR "/supertux.zip")) {
        sx_tanmatsu_fatal(
            "The game's data is not there, or not whole.\n\nInstall SuperTux again from the app repository on the "
            "SD card, or copy supertux.zip to the folder supertux on the card.");
    }
    sx_tanmatsu_start();
    tpk_heartbeat_note("boot watchdog: off after %d tries", watchdog);
}
