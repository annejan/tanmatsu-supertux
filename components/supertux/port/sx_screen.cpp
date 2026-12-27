// SPDX-FileCopyrightText: 2000-2004 Bill Kendrick, Tobias Glaesser, Ingo Ruhnke and the SuperTux team
// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// In the place of the engine's screen.cpp: fills and gradients for the list
// of sx_draw.c, and the picture that goes to the panel.

#include "screen.h"

#include <math.h>

#include "globals.h"
#include "sx_app.h"
#include "sx_draw.h"
#include "sx_engine.h"
#include "sx_platform.h"
#include "sx_stats.h"

// 60 pictures a second at most.
#define PICTURE_US 16667

void clearscreen(int r, int g, int b) {
    sx_draw_fill(0, 0, screen->w, screen->h, r, g, b, 255);
}

void drawgradient(Color top, Color bottom) {
    const int from[3] = {top.red, top.green, top.blue}, to[3] = {bottom.red, bottom.green, bottom.blue};
    sx_draw_gradient(from, to);
}

void fillrect(float x, float y, float w, float h, int r, int g, int b, int a) {
    if (w < 0) {
        x += w;
        w = -w;
    }
    if (h < 0) {
        y += h;
        h = -h;
    }
    sx_draw_fill((int)floorf(x), (int)floorf(y), (int)w, (int)h, r, g, b, a);
}

void flipscreen(void) {
    static uint32_t last, done;
    // A steady pace: a picture that is late does not make the next ones early.
    const uint32_t spent = sxp_micros() - done;
    uint32_t       wait  = sxp_micros() - last;
    while (wait < PICTURE_US) {
        sxp_delay_ms((PICTURE_US - wait + 999) / 1000);
        wait = sxp_micros() - last;
    }
    last = wait < 2 * PICTURE_US ? last + PICTURE_US : sxp_micros();

    const uint32_t start = sxp_micros();
    uint16_t*      out   = sxp_picture();
    const uint32_t from  = sxp_micros();
    sx_draw_render(out);
    const uint32_t to = sxp_micros();
    sxp_present(out, screen->w, screen->h);
    const unsigned count = sx_draw_clear();
    done                 = sxp_micros();
    sx_count_frame(spent, to - from, from - start + done - to, count);
    sx_settings_changed();
}

void updatescreen(void) {
    flipscreen();
}

void update_rect(SDL_Surface*, Sint32, Sint32, Sint32, Sint32) {
}

void fadeout() {
    clearscreen(0, 0, 0);
    white_text->draw_align("Loading...", screen->w / 2, screen->h / 2, A_HMIDDLE, A_TOP);
    flipscreen();
}

// Only the intro of the engine's debug mode fades.
void fade(const std::string&, int, bool) {
}

void drawline(int, int, int, int, int, int, int, int) {
}
