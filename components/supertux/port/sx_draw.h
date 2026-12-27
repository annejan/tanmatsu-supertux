// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The renderer: sprites in RGB565 with 5 bits of transparency, a list of what
// one picture shows, and the drawing of that list in strips, on both cores.

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct sx_sprite sx_sprite_t;

enum {
    SX_SOLID  = 1,  // ignore the transparency, and dither: a background
    SX_SHADOW = 2,  // black in the shape of the picture
};

// Makes a sprite from RGBA pixels, `stride` pixels a line. NULL: no memory.
sx_sprite_t* sx_sprite_make(const uint8_t* rgba, int stride, int w, int h, int how);
// Freed after the next picture: the list may still show it.
void   sx_sprite_free(sx_sprite_t* s);
int    sx_sprite_w(const sx_sprite_t* s);
int    sx_sprite_h(const sx_sprite_t* s);
size_t sx_sprite_bytes(const sx_sprite_t* s);

// The size of the picture. The list starts empty and black.
void sx_draw_size(int w, int h);

// Adds to the list. `alpha` is 0 to 255.
void sx_draw_sprite(const sx_sprite_t* s, int sx, int sy, int x, int y, int w, int h, int alpha);
void sx_draw_fill(int x, int y, int w, int h, int r, int g, int b, int alpha);
void sx_draw_gradient(const int top[3], const int bottom[3]);

// Draws the list into `out`, turned as the panel is: the picture's columns
// are the lines, each from the bottom up (sx_platform.h). The list stays.
void sx_draw_render(uint16_t* out);
// For a measurement: no strips in internal RAM.
void sx_draw_direct(bool on);
// The list as a picture of its own, for a dialog on top of it.
sx_sprite_t* sx_draw_capture(void);
// An empty list, and the freed sprites go. Returns how long the list was.
unsigned sx_draw_clear(void);

#ifdef __cplusplus
}
#endif
