// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Input on the badge: its keyboard, and a USB keyboard, gamepad and mouse,
// which may come and go at any time. From tanmatsu-titus' input file.
//
// F5 (the blue cloud) changes the size of the picture (sx_sdl.c). The volume
// keys change the speaker's volume; the power button leaves.

#include "sx_input.h"

#include <stdatomic.h>
#include <string.h>

#include "badge_hid_host.h"
#include "bsp/input.h"
#include "bsp/power.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "tpk_crashlog.h"
#include "sx_app.h"
#include "sx_pad.h"
#include "sx_tanmatsu.h"

typedef struct {
    uint16_t pc;
    uint8_t  key;
} key_map_t;

// PC set 1 (BSP) to SDL scancode.
static const key_map_t key_map[] = {
    {BSP_INPUT_SCANCODE_ESC, 41},
    {BSP_INPUT_SCANCODE_ENTER, 40},
    {BSP_INPUT_SCANCODE_ESCAPED_KPENTER, 88},
    {BSP_INPUT_SCANCODE_BACKSPACE, 42},
    {BSP_INPUT_SCANCODE_TAB, 43},
    {BSP_INPUT_SCANCODE_SPACE, 44},
    {BSP_INPUT_SCANCODE_1, 30},
    {BSP_INPUT_SCANCODE_2, 31},
    {BSP_INPUT_SCANCODE_3, 32},
    {BSP_INPUT_SCANCODE_4, 33},
    {BSP_INPUT_SCANCODE_5, 34},
    {BSP_INPUT_SCANCODE_6, 35},
    {BSP_INPUT_SCANCODE_7, 36},
    {BSP_INPUT_SCANCODE_8, 37},
    {BSP_INPUT_SCANCODE_9, 38},
    {BSP_INPUT_SCANCODE_0, 39},
    {BSP_INPUT_SCANCODE_A, 4},
    {BSP_INPUT_SCANCODE_B, 5},
    {BSP_INPUT_SCANCODE_C, 6},
    {BSP_INPUT_SCANCODE_D, 7},
    {BSP_INPUT_SCANCODE_E, 8},
    {BSP_INPUT_SCANCODE_F, 9},
    {BSP_INPUT_SCANCODE_G, 10},
    {BSP_INPUT_SCANCODE_H, 11},
    {BSP_INPUT_SCANCODE_I, 12},
    {BSP_INPUT_SCANCODE_J, 13},
    {BSP_INPUT_SCANCODE_K, 14},
    {BSP_INPUT_SCANCODE_L, 15},
    {BSP_INPUT_SCANCODE_M, 16},
    {BSP_INPUT_SCANCODE_N, 17},
    {BSP_INPUT_SCANCODE_O, 18},
    {BSP_INPUT_SCANCODE_P, 19},
    {BSP_INPUT_SCANCODE_Q, 20},
    {BSP_INPUT_SCANCODE_R, 21},
    {BSP_INPUT_SCANCODE_S, 22},
    {BSP_INPUT_SCANCODE_T, 23},
    {BSP_INPUT_SCANCODE_U, 24},
    {BSP_INPUT_SCANCODE_V, 25},
    {BSP_INPUT_SCANCODE_W, 26},
    {BSP_INPUT_SCANCODE_X, 27},
    {BSP_INPUT_SCANCODE_Y, 28},
    {BSP_INPUT_SCANCODE_Z, 29},
    {BSP_INPUT_SCANCODE_MINUS, 45},
    {BSP_INPUT_SCANCODE_EQUAL, 46},
    {BSP_INPUT_SCANCODE_LEFTBRACE, 47},
    {BSP_INPUT_SCANCODE_RIGHTBRACE, 48},
    {BSP_INPUT_SCANCODE_BACKSLASH, 49},
    {BSP_INPUT_SCANCODE_SEMICOLON, 51},
    {BSP_INPUT_SCANCODE_APOSTROPHE, 52},
    {BSP_INPUT_SCANCODE_GRAVE, 53},
    {BSP_INPUT_SCANCODE_COMMA, 54},
    {BSP_INPUT_SCANCODE_DOT, 55},
    {BSP_INPUT_SCANCODE_SLASH, 56},
    {BSP_INPUT_SCANCODE_CAPSLOCK, 57},
    {BSP_INPUT_SCANCODE_F1, 58},
    {BSP_INPUT_SCANCODE_F2, 59},
    {BSP_INPUT_SCANCODE_F3, 60},
    {BSP_INPUT_SCANCODE_F4, 61},
    {BSP_INPUT_SCANCODE_F5, 62},
    {BSP_INPUT_SCANCODE_F6, 63},
    {BSP_INPUT_SCANCODE_F7, 64},
    {BSP_INPUT_SCANCODE_F8, 65},
    {BSP_INPUT_SCANCODE_F9, 66},
    {BSP_INPUT_SCANCODE_F10, 67},
    {BSP_INPUT_SCANCODE_F11, 68},
    {BSP_INPUT_SCANCODE_F12, 69},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_INSERT, 73},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_HOME, 74},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_PGUP, 75},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_DEL, 76},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_END, 77},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_PGDN, 78},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_RIGHT, 79},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_LEFT, 80},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_DOWN, 81},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_UP, 82},
    {BSP_INPUT_SCANCODE_LEFTCTRL, 224},
    {BSP_INPUT_SCANCODE_LEFTSHIFT, 225},
    {BSP_INPUT_SCANCODE_LEFTALT, 226},
    {BSP_INPUT_SCANCODE_ESCAPED_RCTRL, 228},
    {BSP_INPUT_SCANCODE_RIGHTSHIFT, 229},
    {BSP_INPUT_SCANCODE_ESCAPED_RALT, 230},
};

// The game's event queue

#define QUEUE_SIZE 128
static sxp_event_t queue[QUEUE_SIZE];
static int         queue_head, queue_count;

static void push(int type, uint32_t code, int x, int y) {
    if (queue_count < QUEUE_SIZE) {
        queue[(queue_head + queue_count) % QUEUE_SIZE] =
            (sxp_event_t){.type = type, .code = code, .x = x, .y = y};
        queue_count++;
    }
}

static void handle_scancode(uint32_t code) {
    const bool pressed = (code & BSP_INPUT_SCANCODE_RELEASE_MODIFIER) == 0;
    code &= ~(uint32_t)BSP_INPUT_SCANCODE_RELEASE_MODIFIER;
    for (size_t i = 0; i < sizeof(key_map) / sizeof(key_map[0]); i++) {
        if (key_map[i].pc == code) {
            push(pressed ? SXP_KEY_DOWN : SXP_KEY_UP, key_map[i].key, 0, 0);
            return;
        }
    }
}

// The gamepad. A task samples it every 10 ms: the game looks once in a frame
// (17 ms or more), and a quick tap must not be lost.

// How far the stick must go to count as the D-pad, of 128.
#define STICK 56

static atomic_uint pad_now;   // the buttons down at the last sample
static atomic_uint pad_seen;  // and every button down since the game looked

static void sample_pad(void) {
    badge_hid_state_t st;
    badge_hid_get_state(&st);
    // Not device_connected: the kit clears it when any device leaves, and a
    // gamepad would be dead after a mouse is unplugged. gamepad_seen goes
    // false when the gamepad itself leaves.
    if (!st.gamepad_seen) {
        atomic_store(&pad_now, 0);
        return;
    }
    const gamepad_report_t* g = &st.gamepad;
    if (!g->valid) {
        return;
    }
    uint32_t b = 0;
    b |= g->buttons.a ? SX_PAD_A : 0;
    b |= g->buttons.b ? SX_PAD_B : 0;
    b |= g->buttons.x ? SX_PAD_X : 0;
    b |= g->buttons.y ? SX_PAD_Y : 0;
    b |= g->buttons.start ? SX_PAD_START : 0;
    b |= g->buttons.select ? SX_PAD_BACK : 0;
    b |= g->buttons.l1 || g->buttons.l2 || g->lt > 64 ? SX_PAD_L : 0;
    b |= g->buttons.r1 || g->buttons.r2 || g->rt > 64 ? SX_PAD_R : 0;
    b |= g->dpad_up || g->ly < 128 - STICK ? SX_PAD_UP : 0;
    b |= g->dpad_down || g->ly > 128 + STICK ? SX_PAD_DOWN : 0;
    b |= g->dpad_left || g->lx < 128 - STICK ? SX_PAD_LEFT : 0;
    b |= g->dpad_right || g->lx > 128 + STICK ? SX_PAD_RIGHT : 0;
    atomic_store(&pad_now, b);
    atomic_fetch_or(&pad_seen, b);
}

static void poll_pad(void) {
    static uint32_t was;
    const uint32_t  now = atomic_load(&pad_now), seen = atomic_exchange(&pad_seen, 0) | now;
    if (seen != was) {
        push(SXP_PAD, seen, 0, 0);
        was = seen;
    }
}

// The mouse: badge_hid keeps a running total of how far it moved.
static void poll_mouse(void) {
    static uint32_t   sequence;
    static int        x, y;
    static bool       known;
    static uint8_t    down;
    badge_hid_state_t st;
    badge_hid_get_state(&st);
    if (!st.mouse_seen) {
        // Unplugged with a button down.
        for (int i = 0; i < 2; i++) {
            if (down & 1 << i) {
                push(SXP_MOUSE_UP, i == 0 ? 1 : 3, 0, 0);
            }
        }
        down  = 0;
        known = false;
        return;
    }
    if (st.sequence == sequence) {
        return;
    }
    // Again, and now with the presses and releases, which this clears.
    badge_hid_take_state(&st, true, false);
    sequence = st.sequence;
    if (known && (st.mouse_x != x || st.mouse_y != y)) {
        push(SXP_MOUSE_MOVE, 0, st.mouse_x - x, st.mouse_y - y);
    }
    known = true;
    x     = st.mouse_x;
    y     = st.mouse_y;
    // A tap between two looks is a press and a release.
    const uint8_t now = st.mouse.buttons.val & 3, pressed = st.mouse_pressed & 3;
    for (int i = 0; i < 2; i++) {
        const uint8_t  bit    = (uint8_t)(1 << i);
        const uint32_t button = i == 0 ? 1 : 3;
        if (((now | pressed) & bit) && !(down & bit)) {
            push(SXP_MOUSE_DOWN, button, 0, 0);
            down |= bit;
        }
        if (!(now & bit) && (down & bit)) {
            push(SXP_MOUSE_UP, button, 0, 0);
            down &= (uint8_t)~bit;
        }
    }
}

// The BSP's input queue has 32 places, and what does not fit is lost. A
// task takes the events from it at once into a queue with more room.
static QueueHandle_t bsp_queue, game_queue;
static TaskHandle_t  drain_handle;

static void drain_task(void* arg) {
    (void)arg;
    bsp_input_event_t event;
    for (;;) {
        if (xQueueReceive(bsp_queue, &event, pdMS_TO_TICKS(10)) == pdTRUE) {
            // The power button here and not in sx_input_poll(): a game that
            // loads or hangs does not get there.
            if (event.type == INPUT_EVENT_TYPE_ACTION) {
                if (event.args_action.type == BSP_INPUT_ACTION_TYPE_POWER_BUTTON && event.args_action.state) {
                    sx_tanmatsu_leave();
                }
            } else if (event.type == INPUT_EVENT_TYPE_SCANCODE) {
                xQueueSend(game_queue, &event, 0);
            } else if (event.type == INPUT_EVENT_TYPE_NAVIGATION && event.args_navigation.state) {
                const int step = event.args_navigation.key == BSP_INPUT_NAVIGATION_KEY_VOLUME_UP     ? 5
                                 : event.args_navigation.key == BSP_INPUT_NAVIGATION_KEY_VOLUME_DOWN ? -5
                                                                                                     : 0;
                if (step != 0) {
                    const int volume = sx_volume + step;
                    sx_volume        = volume < 0 ? 0 : (volume > 100 ? 100 : volume);
                    sxp_audio_volume(sx_volume);
                }
            }
        }
        sample_pad();
    }
}

// USB keyboards go straight into the BSP's input queue, like the built-in
// one; the gamepad is asked for its state in sample_pad().
static void usb_task(void* arg) {
    (void)arg;
    // Let the game get through its start before the USB host claims its share.
    vTaskDelay(pdMS_TO_TICKS(3000));
    esp_err_t err = bsp_power_set_usb_host_boost_enabled(true);
    if (err == ESP_OK) {
        err = badge_hid_init(bsp_queue);
        if (err != ESP_OK) {
            bsp_power_set_usb_host_boost_enabled(false);
        }
    }
    ESP_LOGI("sx-input", "USB keyboard, gamepad and mouse: %s", esp_err_to_name(err));
    vTaskDelete(NULL);
}

void sx_input_start(void) {
    if (bsp_input_get_queue(&bsp_queue) != ESP_OK || bsp_queue == NULL) {
        return;
    }
    game_queue = xQueueCreate(128, sizeof(bsp_input_event_t));
    if (game_queue == NULL ||
        xTaskCreatePinnedToCore(drain_task, "sx-input", 4096, NULL, 6, &drain_handle, 1) != pdPASS) {
        ESP_LOGE("sx-input", "Could not start the input task");
    }
    // The HID host logs every report.
    esp_log_level_set("BADGE_HID_HOST", ESP_LOG_WARN);
    xTaskCreatePinnedToCore(usb_task, "sx-usb", 4096, NULL, 4, NULL, 1);
}

void sx_input_stop(void) {
    if (drain_handle != NULL && drain_handle != xTaskGetCurrentTaskHandle()) {
        vTaskDelete(drain_handle);
        drain_handle = NULL;
    }
}

bool sx_input_poll(sxp_event_t* ev) {
    if (queue_count == 0) {
        bsp_input_event_t event;
        while (game_queue != NULL && queue_count < QUEUE_SIZE - 16 && xQueueReceive(game_queue, &event, 0) == pdTRUE) {
            handle_scancode(event.args_scancode.scancode);
        }
        poll_pad();
        poll_mouse();
    }
    if (queue_count == 0) {
        return false;
    }
    *ev        = queue[queue_head];
    queue_head = (queue_head + 1) % QUEUE_SIZE;
    queue_count--;
    return true;
}
