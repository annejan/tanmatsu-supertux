// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// (Relicensed from GPL-2.0-or-later to MIT by its author for this port.)
//
// From tanmatsu-openttd's ottd_screen.c, but for a picture that is turned as
// the panel is.

#include "sx_text.h"

#include <string.h>

#include "sx_font.h"
#include "sx_platform.h"

#define SCALE   2
#define CHAR_W  (8 * SCALE)
#define LINE_H  (15 * SCALE)
#define MARGIN  48
#define COLUMNS 44

#define WHITE 0xFFFF
#define GREY  0xA514
#define GOLD  0xD508

static uint16_t* out;

static void fill(int x0, int y0, int w, int h, uint16_t colour) {
    for (int y = y0 < 0 ? 0 : y0; y < y0 + h && y < SXP_MAX_H; y++) {
        for (int x = x0 < 0 ? 0 : x0; x < x0 + w && x < SXP_MAX_W; x++) {
            out[x * SXP_MAX_H + SXP_MAX_H - 1 - y] = colour;
        }
    }
}

// One line of at most n characters. What the font lacks is a question mark.
static void text(int x, int y, const char* s, size_t n, uint16_t colour) {
    for (; n > 0 && *s != '\0'; n--, s++, x += CHAR_W) {
        const unsigned char c     = (unsigned char)*s;
        const uint8_t*      glyph = sx_font[(c >= 32 && c < 127 ? c : '?') - 32];
        for (int row = 0; row < 16; row++) {
            for (int bit = 0; bit < 8; bit++) {
                if (glyph[row] & (0x80 >> bit)) {
                    fill(x + bit * SCALE, y + row * SCALE, SCALE, SCALE, colour);
                }
            }
        }
    }
}

// A text of more lines, broken at a space where a line is too long.
static void paragraph(int y, const char* s, uint16_t colour) {
    while (*s != '\0') {
        size_t      n    = strcspn(s, "\n");
        const char* next = s + n + (s[n] == '\n' ? 1 : 0);
        if (n > COLUMNS) {
            n = COLUMNS;
            while (n > 0 && s[n] != ' ') {
                n--;
            }
            next = s + n + 1;
            if (n == 0) {  // one long word: a path
                n    = COLUMNS;
                next = s + n;
            }
        }
        text(MARGIN, y, s, n, colour);
        y += LINE_H;
        s = next;
    }
}

void sx_text_screen(uint16_t* picture, const char* message, const char* footer) {
    out = picture;
    memset(out, 0, SXP_MAX_W * SXP_MAX_H * sizeof(uint16_t));
    paragraph(32, "SuperTux", GOLD);
    paragraph(32 + 2 * LINE_H, message, WHITE);
    if (footer != NULL) {
        text(MARGIN, SXP_MAX_H - 32 - LINE_H, footer, COLUMNS, GREY);
    }
}
