// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What the port's engine side needs from the machine below it. The badge has
// it in sx_tanmatsu.c, a PC in host/host_platform.c.

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// The largest picture: the panel.
#define SXP_MAX_W 800
#define SXP_MAX_H 480

#define SXP_AUDIO_RATE 44100

typedef enum {
    SXP_NONE = 0,
    SXP_KEY_DOWN,    // code: a USB keyboard's number for the key
    SXP_KEY_UP,      //
    SXP_PAD,         // code: the gamepad's buttons that are down (sx_pad.h)
    SXP_MOUSE_MOVE,  // x, y: how far
    SXP_MOUSE_DOWN,  // code: 1 left, 3 right
    SXP_MOUSE_UP,    //
    SXP_QUIT,        // the power button
} sxp_event_type_t;

typedef struct {
    sxp_event_type_t type;
    uint32_t         code;
    int              x, y;
} sxp_event_t;

// A picture of SXP_MAX_W x SXP_MAX_H RGB565 pixels that nothing reads now.
uint16_t* sxp_picture(void);
// Shows the left w pixels and top h lines of it, lines w pixels apart.
void sxp_present(const uint16_t* picture, int w, int h);

// Calls fn(0) to fn(count - 1), on more than one core where there is one.
void sxp_parallel(void (*fn)(int number), int count);
// Calls fn once, on a thread of its own, while the game goes on.
void sxp_background(void (*fn)(void));

uint32_t sxp_ticks_ms(void);
uint32_t sxp_micros(void);
void     sxp_delay_ms(uint32_t ms);

bool sxp_poll(sxp_event_t* ev);

// Fills `frames` stereo frames of signed 16 bit at SXP_AUDIO_RATE.
typedef void (*sxp_audio_fill_t)(int16_t* samples, int frames);
bool sxp_audio_start(sxp_audio_fill_t fill);
void sxp_audio_volume(int percent);
void sxp_audio_lock(void);
void sxp_audio_unlock(void);
void sxp_file_lock(void);  // two threads read the pack
void sxp_file_unlock(void);

// A line for the log.
void sxp_log(bool error, const char* line);

// The folder for the settings, the saved games and the player's own levels.
const char* sxp_save_dir(void);

// The end of the program. `why` is NULL at a normal end, and otherwise goes
// on the screen.
void sxp_exit(const char* why) __attribute__((noreturn));

#ifdef __cplusplus
}
#endif
