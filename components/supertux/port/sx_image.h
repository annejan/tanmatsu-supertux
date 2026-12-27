// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The pictures as sprites. Each part of a picture is made once and shared;
// what nobody uses any more stays for a while, because the engine loads all
// its pictures again when Tux loses a life.

#pragma once

#include <stddef.h>

#include "sx_draw.h"

#ifdef __cplusplus
extern "C" {
#endif

// A part of a picture file, or all of it when w is 0. NULL: not there.
const sx_sprite_t* sx_image_get(const char* name, int x, int y, int w, int h, int how);
// A picture as large as the screen: scaled to fill it, the rest cut off.
const sx_sprite_t* sx_image_cover(const char* name, int w, int h);
void               sx_image_put(const sx_sprite_t* s);

typedef struct {
    unsigned sprites, decoded;
    size_t   bytes, idle_bytes;
    unsigned decode_ms;
} sx_image_stats_t;
void sx_image_stats(sx_image_stats_t* out);

#ifdef __cplusplus
}
#endif
