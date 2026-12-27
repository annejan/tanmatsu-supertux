// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "sx_image.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sx_files.h"
#include "sx_platform.h"

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_SIMD
#define STBI_NO_THREAD_LOCALS
#include "stb_image.h"
#pragma GCC diagnostic pop

// How much of what nobody uses is kept.
#define IDLE_MAX (4 * 1024 * 1024)

typedef struct item {
    struct item* next;
    sx_sprite_t* sprite;
    unsigned     hash, users, used_at;
    short        x, y, w, h, how;
    char         name[];
} item_t;

#define HOW_COVER 64

#define BUCKETS 512
static item_t*          buckets[BUCKETS];
static sx_image_stats_t stats;
static unsigned         now;

// The picture that was decoded last: the parts of a sheet follow each other.
static char     sheet_name[200];
static uint8_t* sheet;
static int      sheet_w, sheet_h;

static unsigned hash_of(const char* name, int x, int y, int w, int h, int how) {
    unsigned v = 2166136261u;
    for (; *name != '\0'; name++) {
        v = (v ^ (unsigned char)*name) * 16777619u;
    }
    const int more[5] = {x, y, w, h, how};
    for (int i = 0; i < 5; i++) {
        v = (v ^ (unsigned)more[i]) * 16777619u;
    }
    return v;
}

static bool decode(const char* name) {
    if (sheet != NULL && strcmp(name, sheet_name) == 0) {
        return true;
    }
    stbi_image_free(sheet);
    sheet               = NULL;
    const uint32_t from = sxp_micros();
    size_t         size;
    uint8_t*       file = sx_file_read(name, &size);
    if (file == NULL) {
        return false;
    }
    int parts;
    sheet = stbi_load_from_memory(file, (int)size, &sheet_w, &sheet_h, &parts, 4);
    free(file);
    snprintf(sheet_name, sizeof(sheet_name), "%s", name);
    stats.decoded++;
    stats.decode_ms += (sxp_micros() - from + 500) / 1000;
    return sheet != NULL;
}

// Idle sprites go, the longest unused first, until the rest fits.
static void trim(void) {
    while (stats.idle_bytes > IDLE_MAX) {
        item_t** oldest = NULL;
        for (int b = 0; b < BUCKETS; b++) {
            for (item_t** i = &buckets[b]; *i != NULL; i = &(*i)->next) {
                if ((*i)->users == 0 && (oldest == NULL || (*i)->used_at < (*oldest)->used_at)) {
                    oldest = i;
                }
            }
        }
        if (oldest == NULL) {
            return;
        }
        item_t*      i = *oldest;
        const size_t n = sx_sprite_bytes(i->sprite);
        *oldest        = i->next;
        stats.idle_bytes -= n;
        stats.bytes -= n;
        stats.sprites--;
        sx_sprite_free(i->sprite);
        free(i);
    }
}

static uint8_t* cover(int w, int h) {
    uint8_t* out = malloc((size_t)w * (size_t)h * 4);
    if (out == NULL) {
        return NULL;
    }
    // In 1/65536 of a pixel of the picture.
    const int across = (int)((int64_t)sheet_w * 65536 / w), down = (int)((int64_t)sheet_h * 65536 / h);
    const int step   = across < down ? across : down;
    const int left   = (int)(((int64_t)sheet_w * 65536 - (int64_t)step * w) / 2);
    const int top    = (int)(((int64_t)sheet_h * 65536 - (int64_t)step * h) / 2);
    for (int y = 0; y < h; y++) {
        const int      fy = top + y * step, y0 = fy >> 16, y1 = y0 + 1 < sheet_h ? y0 + 1 : y0;
        const unsigned py = (unsigned)(fy >> 8) & 255;
        for (int x = 0; x < w; x++) {
            const int      fx = left + x * step, x0 = fx >> 16, x1 = x0 + 1 < sheet_w ? x0 + 1 : x0;
            const unsigned px = (unsigned)(fx >> 8) & 255;
            const uint8_t *a = sheet + 4 * (y0 * sheet_w + x0), *b = sheet + 4 * (y0 * sheet_w + x1);
            const uint8_t *c = sheet + 4 * (y1 * sheet_w + x0), *d = sheet + 4 * (y1 * sheet_w + x1);
            uint8_t*       to = out + 4 * (y * w + x);
            for (int i = 0; i < 3; i++) {
                to[i] = (uint8_t)(((a[i] * (256 - px) + b[i] * px) * (256 - py) + (c[i] * (256 - px) + d[i] * px) * py) >>
                                  16);
            }
            to[3] = 255;
        }
    }
    return out;
}

static const sx_sprite_t* get(const char* name, int x, int y, int w, int h, int how) {
    const unsigned hash = hash_of(name, x, y, w, h, how);
    now++;
    for (item_t* i = buckets[hash % BUCKETS]; i != NULL; i = i->next) {
        if (i->hash == hash && i->x == x && i->y == y && i->w == w && i->h == h && i->how == how &&
            strcmp(i->name, name) == 0) {
            if (i->users++ == 0) {
                stats.idle_bytes -= sx_sprite_bytes(i->sprite);
            }
            i->used_at = now;
            return i->sprite;
        }
    }
    if (!decode(name)) {
        return NULL;
    }
    sx_sprite_t* sprite = NULL;
    if ((how & HOW_COVER) != 0) {
        uint8_t* pixels = cover(w, h);
        if (pixels != NULL) {
            sprite = sx_sprite_make(pixels, w, w, h, SX_SOLID);
            free(pixels);
        }
    } else {
        const int pw = w == 0 ? sheet_w : w, ph = w == 0 ? sheet_h : h;
        if (x >= 0 && y >= 0 && x + pw <= sheet_w && y + ph <= sheet_h) {
            sprite = sx_sprite_make(sheet + 4 * (y * sheet_w + x), sheet_w, pw, ph, how);
        } else {
            // Partly beside the sheet: that part stays empty, as with SDL.
            uint8_t* pixels = calloc((size_t)pw * (size_t)ph, 4);
            if (pixels != NULL) {
                for (int j = 0; j < ph; j++) {
                    for (int i = 0; i < pw; i++) {
                        if (x + i >= 0 && x + i < sheet_w && y + j >= 0 && y + j < sheet_h) {
                            memcpy(pixels + 4 * (j * pw + i), sheet + 4 * ((y + j) * sheet_w + x + i), 4);
                        }
                    }
                }
                sprite = sx_sprite_make(pixels, pw, pw, ph, how);
                free(pixels);
            }
        }
    }
    item_t* i = sprite != NULL ? malloc(sizeof(*i) + strlen(name) + 1) : NULL;
    if (i == NULL) {
        sx_sprite_free(sprite);
        sxp_log(true, "No memory for a picture");
        return NULL;
    }
    *i = (item_t){.next = buckets[hash % BUCKETS], .sprite = sprite, .hash = hash, .users = 1, .used_at = now,
                  .x = (short)x, .y = (short)y, .w = (short)w, .h = (short)h, .how = (short)how};
    strcpy(i->name, name);
    buckets[hash % BUCKETS] = i;
    stats.sprites++;
    stats.bytes += sx_sprite_bytes(sprite);
    return sprite;
}

const sx_sprite_t* sx_image_get(const char* name, int x, int y, int w, int h, int how) {
    return get(name, x, y, w, h, how);
}

const sx_sprite_t* sx_image_cover(const char* name, int w, int h) {
    return get(name, 0, 0, w, h, HOW_COVER);
}

void sx_image_put(const sx_sprite_t* s) {
    if (s == NULL) {
        return;
    }
    for (int b = 0; b < BUCKETS; b++) {
        for (item_t* i = buckets[b]; i != NULL; i = i->next) {
            if (i->sprite == s) {
                if (i->users > 0 && --i->users == 0) {
                    i->used_at = ++now;
                    stats.idle_bytes += sx_sprite_bytes(s);
                    trim();
                }
                return;
            }
        }
    }
}

void sx_image_stats(sx_image_stats_t* out) {
    *out = stats;
}
