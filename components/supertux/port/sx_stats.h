// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Where the time goes, for the heartbeat line on the badge and the end of a
// run on a PC. Taking the numbers sets them to zero.

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t frames;      // pictures shown
    uint32_t game_us;     // the game between two pictures, without its waiting
    uint32_t render_us;   // drawing
    uint32_t render_max;  // the longest
    uint32_t present_us;  // waiting for a free picture, and handing it over
    uint32_t commands;    // things drawn
    uint32_t mix_us;      // in the sound callback
    uint32_t mix_worst;
    uint32_t mix_frames;  // stereo frames made
    uint32_t mix_peak;    // the loudest sample
} sx_stats_t;

void sx_count_frame(uint32_t game_us, uint32_t render_us, uint32_t present_us, uint32_t commands);
void sx_count_mix(uint32_t us, const int16_t* samples, int frames);
void sx_take_stats(sx_stats_t* out);

#ifdef __cplusplus
}
#endif
