// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "sx_draw.h"

#include <stdlib.h>
#include <string.h>

#include "sx_platform.h"

// A sprite is cut in columns of 32 pixels, so that a part of a wide sheet
// (a letter) starts near its place. Each line of a column is a row of spans:
//   how many pixels to skip | how many follow, plus MIXED
// and then the pixels: RGB565, or for MIXED pairs of RGB565 and 1 to 31. The
// line ends with a span of 0 pixels. A solid sprite is plain RGB565.
#define COLUMN 32
#define MIXED  0x80

struct sx_sprite {
    struct sx_sprite* next_dead;
    int               w, h;
    size_t            bytes;
    uint32_t*         lines;  // per column, per line: where the spans start; NULL: solid
    uint16_t*         data;
};

static uint16_t to565(int r, int g, int b) {
    return (uint16_t)(((r * 31 + 127) / 255) << 11 | ((g * 63 + 127) / 255) << 5 | ((b * 31 + 127) / 255));
}

// Sixteen steps between two colours, by place.
static const uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

static uint16_t dithered(int r, int g, int b, int x, int y) {
    const int t = bayer[y & 3][x & 3] * 16 + 8;  // of 256
    return (uint16_t)(((r * 31 * 256 / 255 + t) >> 8) << 11 | ((g * 63 * 256 / 255 + t) >> 8) << 5 |
                      ((b * 31 * 256 / 255 + t) >> 8));
}

static int alpha31(int a) {
    return (a * 31 + 127) / 255;
}

// The spans of one line of one column. Returns how many places they take;
// writes them when `out` is not NULL.
static size_t encode(const uint8_t* p, int n, bool shadow, uint16_t* out) {
    size_t used = 0;
    int    x = 0, from = 0;
    while (x < n) {
        const int a = alpha31(p[4 * x + 3]);
        if (a == 0) {
            x++;
            continue;
        }
        const bool mixed = a != 31;
        int        end   = x;
        while (end < n && alpha31(p[4 * end + 3]) != 0 && (alpha31(p[4 * end + 3]) != 31) == mixed) {
            end++;
        }
        if (out != NULL) {
            out[used] = (uint16_t)((x - from) << 8 | (end - x) | (mixed ? MIXED : 0));
        }
        used++;
        for (; x < end; x++) {
            const uint8_t* q = p + 4 * x;
            if (out != NULL) {
                out[used] = shadow ? 0 : to565(q[0], q[1], q[2]);
                if (mixed) {
                    out[used + 1] = (uint16_t)alpha31(q[3]);
                }
            }
            used += mixed ? 2 : 1;
        }
        from = x;
    }
    if (out != NULL) {
        out[used] = 0;
    }
    return used + 1;
}

sx_sprite_t* sx_sprite_make(const uint8_t* rgba, int stride, int w, int h, int how) {
    const bool shadow = (how & SX_SHADOW) != 0;
    bool       solid  = (how & SX_SOLID) != 0;
    const bool dither = solid;
    if (!solid && !shadow) {
        solid = true;
        for (int y = 0; y < h && solid; y++) {
            for (int x = 0; x < w && solid; x++) {
                solid = alpha31(rgba[4 * (y * stride + x) + 3]) == 31;
            }
        }
    }
    const int columns = (w + COLUMN - 1) / COLUMN;
    size_t    lines = 0, pixels = (size_t)w * (size_t)h;
    if (!solid) {
        lines  = (size_t)columns * (size_t)h;
        pixels = 0;
        for (int c = 0; c < columns; c++) {
            const int n = c == columns - 1 ? w - c * COLUMN : COLUMN;
            for (int y = 0; y < h; y++) {
                pixels += encode(rgba + 4 * (y * stride + c * COLUMN), n, shadow, NULL);
            }
        }
    }
    const size_t bytes = sizeof(sx_sprite_t) + lines * sizeof(uint32_t) + pixels * sizeof(uint16_t);
    sx_sprite_t* s     = malloc(bytes);
    if (s == NULL) {
        return NULL;
    }
    *s      = (sx_sprite_t){.w = w, .h = h, .bytes = bytes};
    s->data = (uint16_t*)((uint8_t*)(s + 1) + lines * sizeof(uint32_t));
    if (solid) {
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                const uint8_t* q     = rgba + 4 * (y * stride + x);
                s->data[y * w + x] = dither ? dithered(q[0], q[1], q[2], x, y) : to565(q[0], q[1], q[2]);
            }
        }
        return s;
    }
    s->lines  = (uint32_t*)(s + 1);
    size_t at = 0;
    for (int c = 0; c < columns; c++) {
        const int n = c == columns - 1 ? w - c * COLUMN : COLUMN;
        for (int y = 0; y < h; y++) {
            s->lines[c * h + y] = (uint32_t)at;
            at += encode(rgba + 4 * (y * stride + c * COLUMN), n, shadow, s->data + at);
        }
    }
    return s;
}

static sx_sprite_t* dead;

void sx_sprite_free(sx_sprite_t* s) {
    if (s != NULL) {
        s->next_dead = dead;
        dead         = s;
    }
}

int sx_sprite_w(const sx_sprite_t* s) {
    return s->w;
}

int sx_sprite_h(const sx_sprite_t* s) {
    return s->h;
}

size_t sx_sprite_bytes(const sx_sprite_t* s) {
    return s->bytes;
}

// The list

typedef struct {
    const sx_sprite_t* sprite;  // NULL: a fill, or a gradient
    int16_t            x0, y0, x1, y1;
    int16_t            sx, sy;  // in the sprite, of the place x0, y0
    uint16_t           colour;
    uint8_t            alpha;  // of 32
    uint8_t            gradient;
} command_t;

static command_t* list;
static unsigned   count, room;
static int        width = SXP_MAX_W, height = SXP_MAX_H;
static int        colours[2][3];  // of the gradient; a picture has one at most

void sx_draw_size(int w, int h) {
    width  = w;
    height = h;
    count  = 0;
}

// Cuts the place to the picture. NULL: nothing is left of it.
static command_t* add(int x, int y, int w, int h) {
    const int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    const int x1 = x + w > width ? width : x + w, y1 = y + h > height ? height : y + h;
    if (x0 >= x1 || y0 >= y1) {
        return NULL;
    }
    if (count == room) {
        const unsigned more = room != 0 ? room * 2 : 1024;
        command_t*     big  = realloc(list, more * sizeof(*list));
        if (big == NULL) {
            return NULL;
        }
        list = big;
        room = more;
    }
    command_t* c = &list[count++];
    *c           = (command_t){.x0 = (int16_t)x0, .y0 = (int16_t)y0, .x1 = (int16_t)x1, .y1 = (int16_t)y1};
    c->sx        = (int16_t)(x0 - x);
    c->sy        = (int16_t)(y0 - y);
    c->alpha     = 32;
    return c;
}

static uint8_t alpha32(int alpha) {
    return (uint8_t)(alpha >= 255 ? 32 : (alpha <= 0 ? 0 : (alpha * 32 + 127) / 255));
}

void sx_draw_sprite(const sx_sprite_t* s, int sx, int sy, int x, int y, int w, int h, int alpha) {
    if (s == NULL || alpha <= 0) {
        return;
    }
    if (sx < 0) {
        x -= sx;
        w += sx;
        sx = 0;
    }
    if (sy < 0) {
        y -= sy;
        h += sy;
        sy = 0;
    }
    w            = w > s->w - sx ? s->w - sx : w;
    h            = h > s->h - sy ? s->h - sy : h;
    command_t* c = add(x, y, w, h);
    if (c != NULL) {
        c->sprite = s;
        c->sx     = (int16_t)(c->sx + sx);
        c->sy     = (int16_t)(c->sy + sy);
        c->alpha  = alpha32(alpha);
    }
}

void sx_draw_fill(int x, int y, int w, int h, int r, int g, int b, int alpha) {
    if (alpha <= 0) {
        return;
    }
    command_t* c = add(x, y, w, h);
    if (c != NULL) {
        c->colour = to565(r & 255, g & 255, b & 255);
        c->alpha  = alpha32(alpha);
    }
}

void sx_draw_gradient(const int top[3], const int bottom[3]) {
    command_t* c = add(0, 0, width, height);
    if (c != NULL) {
        c->gradient = 1;
        memcpy(colours[0], top, sizeof(colours[0]));
        memcpy(colours[1], bottom, sizeof(colours[1]));
    }
}

// Drawing

#define SPREAD 0x07E0F81Fu

static inline uint32_t spread(uint32_t c) {
    return (c | c << 16) & SPREAD;
}

static inline uint16_t mix(uint16_t under, uint32_t over, uint32_t alpha) {
    const uint32_t u = spread(under);
    const uint32_t r = (u + (((over - u) * alpha) >> 5)) & SPREAD;
    return (uint16_t)(r | r >> 16);
}

static inline void copy(uint16_t* to, const uint16_t* from, int n) {
    if (n >= 16) {
        memcpy(to, from, (size_t)n * 2);
        return;
    }
    while (n-- > 0) {
        *to++ = *from++;
    }
}

static void fill_line(uint16_t* p, int n, uint16_t colour, uint32_t alpha) {
    if (alpha == 32) {
        while (n-- > 0) {
            *p++ = colour;
        }
        return;
    }
    // over * alpha is the same for all: one multiplication a pixel stays.
    const uint32_t over = spread(colour);
    while (n-- > 0) {
        *p = mix(*p, over, alpha);
        p++;
    }
}

// The pixels from `left` to `right` of one line of one column, at `out`,
// which is the place of the column's first pixel.
static void spans(uint16_t* out, const uint16_t* d, int left, int right, uint32_t alpha) {
    int x = 0;
    for (;;) {
        const unsigned span = *d++;
        int            n    = span & 0x7F;
        if (n == 0) {
            return;
        }
        x += span >> 8;
        if (x >= right) {
            return;
        }
        const bool mixed = (span & MIXED) != 0;
        const int  end   = x + n;
        int        from = x < left ? left : x, to = end > right ? right : end;
        if (!mixed && alpha == 32) {
            if (from < to) {
                copy(out + from, d + (from - x), to - from);
            }
            d += n;
        } else if (!mixed) {
            for (; from < to; from++) {
                out[from] = mix(out[from], spread(d[from - x]), alpha);
            }
            d += n;
        } else {
            for (; from < to; from++) {
                const uint16_t* q = d + 2 * (from - x);
                // 1 to 31 of 31 to 1 to 32 of 32: half and more count one up.
                const uint32_t a = (q[1] + (q[1] >> 4)) * alpha >> 5;
                out[from]        = mix(out[from], spread(q[0]), a);
            }
            d += 2 * n;
        }
        x = end;
    }
}

static void gradient_line(uint16_t* out, int y) {
    // The engine's own: a colour for each pair of lines.
    const int at = y & ~1;
    int       rgb[3];
    for (int i = 0; i < 3; i++) {
        rgb[i] = colours[0][i] + (colours[1][i] - colours[0][i]) * at / height;
        rgb[i] = rgb[i] < 0 ? 0 : (rgb[i] > 255 ? 255 : rgb[i]);
    }
    uint16_t four[4];
    for (int x = 0; x < 4; x++) {
        four[x] = dithered(rgb[0], rgb[1], rgb[2], x, y);
    }
    // Four pixels at a time, as two words: `width` is a multiple of 8.
    uint32_t two[2];
    memcpy(two, four, sizeof(two));
    uint32_t* o = (uint32_t*)(void*)out;
    for (int x = 0; x < width; x += 8, o += 4) {
        o[0] = two[0];
        o[1] = two[1];
        o[2] = two[0];
        o[3] = two[1];
    }
}

static uint16_t* target;

static void draw_command(const command_t* c, int top, int bottom) {
    const int y0 = c->y0 > top ? c->y0 : top, y1 = c->y1 < bottom ? c->y1 : bottom;
    if (y0 >= y1) {
        return;
    }
    const sx_sprite_t* s     = c->sprite;
    const int          n     = c->x1 - c->x0;
    const uint32_t     alpha = c->alpha;
    if (s == NULL) {
        for (int y = y0; y < y1; y++) {
            if (c->gradient) {
                gradient_line(target + y * width, y);
            } else {
                fill_line(target + y * width + c->x0, n, c->colour, alpha);
            }
        }
        return;
    }
    int line = c->sy + (y0 - c->y0);
    if (s->lines == NULL) {
        for (int y = y0; y < y1; y++, line++) {
            uint16_t*       out  = target + y * width + c->x0;
            const uint16_t* from = s->data + line * s->w + c->sx;
            if (alpha == 32) {
                copy(out, from, n);
            } else {
                for (int x = 0; x < n; x++) {
                    out[x] = mix(out[x], spread(from[x]), alpha);
                }
            }
        }
        return;
    }
    const int first = c->sx / COLUMN, last = (c->sx + n - 1) / COLUMN;
    for (int column = first; column <= last; column++) {
        const int       start = column * COLUMN - c->sx;  // of the column, from x0
        const int       left  = start < 0 ? -start : 0;
        const int       right = start + COLUMN > n ? n - start : COLUMN;
        const uint32_t* at    = s->lines + column * s->h + line;
        for (int y = y0; y < y1; y++) {
            spans(target + y * width + c->x0 + start, s->data + *at++, left, right, alpha);
        }
    }
}

#define STRIP 48

static bool covered;

// Whether the first things, side by side from the left, fill the picture: a
// background is two halves. Else black is under them.
static bool covers(void) {
    int to = 0;
    for (unsigned i = 0; i < count && to < width; i++) {
        const command_t* c = &list[i];
        if (c->x0 != to || c->y0 != 0 || c->y1 != height || c->alpha != 32 ||
            (c->sprite != NULL && c->sprite->lines != NULL)) {
            return false;
        }
        to = c->x1;
    }
    return to >= width;
}

static void draw_strip(int number) {
    const int top    = number * STRIP;
    const int bottom = top + STRIP > height ? height : top + STRIP;
    if (!covered) {
        memset(target + top * width, 0, (size_t)(bottom - top) * (size_t)width * 2);
    }
    for (unsigned i = 0; i < count; i++) {
        draw_command(&list[i], top, bottom);
    }
}

void sx_draw_render(uint16_t* out) {
    target  = out;
    covered = covers();
    sxp_parallel(draw_strip, (height + STRIP - 1) / STRIP);
}

sx_sprite_t* sx_draw_capture(void) {
    const size_t pixels = (size_t)width * (size_t)height;
    sx_sprite_t* s      = malloc(sizeof(*s) + pixels * 2);
    if (s == NULL) {
        return NULL;
    }
    *s      = (sx_sprite_t){.w = width, .h = height, .bytes = sizeof(*s) + pixels * 2};
    s->data = (uint16_t*)(s + 1);
    sx_draw_render(s->data);
    return s;
}

unsigned sx_draw_clear(void) {
    const unsigned was = count;
    count              = 0;
    while (dead != NULL) {
        sx_sprite_t* next = dead->next_dead;
        free(dead);
        dead = next;
    }
    return was;
}
