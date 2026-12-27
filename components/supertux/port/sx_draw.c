// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "sx_draw.h"

#include <stdlib.h>
#include <string.h>

#include "sx_platform.h"

// The panel stands on its side: its lines are the columns of the picture, and
// begin at the picture's bottom. Everything below lies as the panel does, so
// that a finished strip is a plain copy: the pixel (x, y) of a picture of h
// lines is pixel h - 1 - y of line x. Only the functions of sx_draw.h take
// places as the player sees them.
//
// A sprite is cut in columns of 32 pixels, so that a part of a wide sheet
// (a letter) starts near its place. Each line of a column is a row of spans:
//   how many pixels to skip | how many follow, plus MIXED
// and then the pixels: RGB565, or for MIXED pairs of RGB565 and 1 to 31. The
// line ends with a span of 0 pixels. A solid sprite is plain RGB565.
#define COLUMN 32
#define MIXED  0x80

struct sx_sprite {
    struct sx_sprite* next_dead;
    int               w, h;  // turned: w is the height of the picture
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

// Pixels `from` to `from` + n of a line of the turned picture.
static void turned(uint8_t* out, const uint8_t* rgba, int stride, int w, int line, int from, int n) {
    const uint8_t* p = rgba + 4 * ((ptrdiff_t)(w - 1 - from) * stride + line);
    for (int i = 0; i < n; i++, p -= 4 * (ptrdiff_t)stride) {
        memcpy(out + 4 * i, p, 4);
    }
}

sx_sprite_t* sx_sprite_make(const uint8_t* rgba, int stride, int picture_w, int picture_h, int how) {
    const int  w = picture_h, h = picture_w;
    uint8_t    part[COLUMN * 4];
    const bool shadow = (how & SX_SHADOW) != 0;
    bool       solid  = (how & SX_SOLID) != 0;
    const bool dither = solid;
    if (!solid && !shadow) {
        solid = true;
        for (int y = 0; y < picture_h && solid; y++) {
            for (int x = 0; x < picture_w && solid; x++) {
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
                turned(part, rgba, stride, w, y, c * COLUMN, n);
                pixels += encode(part, n, shadow, NULL);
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
        for (int c = 0; c < columns; c++) {
            const int from = c * COLUMN, n = c == columns - 1 ? w - from : COLUMN;
            for (int y = 0; y < h; y++) {
                turned(part, rgba, stride, w, y, from, n);
                for (int x = 0; x < n; x++) {
                    const uint8_t* q = part + 4 * x;
                    s->data[y * w + from + x] =
                        dither ? dithered(q[0], q[1], q[2], y, w - 1 - from - x) : to565(q[0], q[1], q[2]);
                }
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
            turned(part, rgba, stride, w, y, c * COLUMN, n);
            at += encode(part, n, shadow, s->data + at);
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
    return s->h;
}

int sx_sprite_h(const sx_sprite_t* s) {
    return s->w;
}

size_t sx_sprite_bytes(const sx_sprite_t* s) {
    return s->bytes;
}

// The list

typedef struct {
    const sx_sprite_t* sprite;  // NULL: a fill, or a gradient
    int16_t            x0, y0, x1, y1;  // turned
    int16_t            sx, sy;  // in the sprite, of the place x0, y0
    uint16_t           colour;
    uint8_t            alpha;  // of 32
    uint8_t            gradient;
} command_t;

static command_t* list;
static unsigned   count, room;
static int        width = SXP_MAX_H, height = SXP_MAX_W;  // turned
static int        colours[2][3];  // of the gradient; a picture has one at most

void sx_draw_size(int w, int h) {
    width  = h;
    height = w;
    count  = 0;
}

// Turns the place, and cuts it to the picture. NULL: nothing is left of it.
static command_t* add(int picture_x, int picture_y, int picture_w, int picture_h) {
    const int x = width - picture_y - picture_h, y = picture_x, w = picture_h, h = picture_w;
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
    w            = w > s->h - sx ? s->h - sx : w;
    h            = h > s->w - sy ? s->w - sy : h;
    command_t* c = add(x, y, w, h);
    if (c != NULL) {
        c->sprite = s;
        c->sx     = (int16_t)(c->sx + s->w - sy - h);
        c->sy     = (int16_t)(c->sy + sx);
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

// The gradient goes along a line and repeats after four of them.
static uint16_t gradient[4][SXP_MAX_H];

static void make_gradient(void) {
    static int made[2][3], made_width;
    if (made_width == width && memcmp(made, colours, sizeof(made)) == 0) {
        return;
    }
    memcpy(made, colours, sizeof(made));
    made_width = width;
    for (int x = 0; x < width; x++) {
        // The engine's own: a colour for each pair of the picture's lines.
        const int line = width - 1 - x, at = line & ~1;
        int       rgb[3];
        for (int i = 0; i < 3; i++) {
            rgb[i] = colours[0][i] + (colours[1][i] - colours[0][i]) * at / width;
            rgb[i] = rgb[i] < 0 ? 0 : (rgb[i] > 255 ? 255 : rgb[i]);
        }
        for (int y = 0; y < 4; y++) {
            gradient[y][x] = dithered(rgb[0], rgb[1], rgb[2], y, line);
        }
    }
}

// `target` is where line 0 would be.
static void draw_command(const command_t* c, uint16_t* target, int top, int bottom) {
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
                memcpy(target + y * width, gradient[y & 3], (size_t)width * 2);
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

// As many lines as a tile has; on the badge a strip is in internal RAM.
#define STRIP 32

static uint16_t* strips[2];  // one for each core
static uint16_t* picture;
static bool      covered, direct;

void sx_draw_direct(bool on) {
    direct = on;
}

// Whether the first things, side by side from the left, fill the picture: a
// background is two halves. Else black is under them.
static bool covers(void) {
    int to = 0;
    for (unsigned i = 0; i < count && to < height; i++) {
        const command_t* c = &list[i];
        if (c->y0 != to || c->x0 != 0 || c->x1 != width || c->alpha != 32 ||
            (c->sprite != NULL && c->sprite->lines != NULL)) {
            return false;
        }
        to = c->y1;
    }
    return to >= height;
}

static void draw_strip(int number, int worker) {
    const int top    = number * STRIP;
    const int bottom = top + STRIP > height ? height : top + STRIP;
    // The picture is in PSRAM. Things lie on top of each other in it, so it
    // is written once, from a strip that is ready.
    uint16_t* const out    = picture + top * width;
    uint16_t* const strip  = direct || strips[worker] == NULL ? out : strips[worker];
    const size_t    bytes  = (size_t)(bottom - top) * (size_t)width * 2;
    uint16_t* const target = strip - top * width;
    if (!covered) {
        memset(strip, 0, bytes);
    }
    for (unsigned i = 0; i < count; i++) {
        draw_command(&list[i], target, top, bottom);
    }
    if (strip != out) {
        memcpy(out, strip, bytes);
    }
}

void sx_draw_render(uint16_t* out) {
    if (strips[0] == NULL) {
        for (int i = 0; i < 2; i++) {
            strips[i] = sxp_fast_memory(STRIP * SXP_MAX_H * 2);
        }
    }
    picture = out;
    covered = covers();
    for (unsigned i = 0; i < count; i++) {
        if (list[i].gradient) {
            make_gradient();
        }
    }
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
