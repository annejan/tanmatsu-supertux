// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// SDL_mixer's part: eight channels for the effects, and one piece of music,
// an Amiga module (libxmp) or an Ogg file (stb_vorbis). A piece is read on a
// thread of its own: the tune for "hurry up" starts in the middle of a level.

#include <SDL_mixer.h>
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "sx_files.h"
#include "sx_platform.h"
#include "sx_stats.h"
#include "xmp.h"

#define STB_VORBIS_HEADER_ONLY
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#include "stb_vorbis.c"

struct Mix_Chunk {
    uint32_t count, rate;
    int16_t  samples[];  // one channel
};

struct Mix_Music {
    char* name;
};

#define CHANNELS 8
#define BLOCK    512

typedef struct {
    const Mix_Chunk* chunk;  // NULL: free
    uint64_t         at;     // 32.32
    uint64_t         step;
    int              left, right;  // of 256
} channel_t;

typedef struct {
    xmp_context xmp;
    stb_vorbis* ogg;
    uint8_t*    file;  // the Ogg file, which is read while it plays
    bool        loops;
    bool        ended;
    uint32_t    at, step;      // 16.16, for an Ogg file of another rate
    int16_t     last[2], next[2];
} piece_t;

// Behind sxp_audio_lock()
static channel_t channels[CHANNELS];
static piece_t*  playing;
static int       reserved;

// What the loader has to do. `wanted` counts the requests: only the last one
// is played.
static atomic_uint wanted;
static char        wanted_name[200];
static bool        wanted_loops;
static atomic_bool loading;

static int16_t clip(int32_t v) {
    return (int16_t)(v > 32767 ? 32767 : (v < -32768 ? -32768 : v));
}

static void ogg_frame(piece_t* p, int16_t out[2]) {
    if (stb_vorbis_get_samples_short_interleaved(p->ogg, 2, out, 2) == 0) {
        out[0] = out[1] = 0;
        if (p->loops) {
            stb_vorbis_seek_start(p->ogg);
        } else {
            p->ended = true;
        }
    }
}

static void play_piece(piece_t* p, int16_t* out, int frames) {
    memset(out, 0, (size_t)frames * 4);
    if (p == NULL || p->ended) {
        return;
    }
    if (p->xmp != NULL) {
        p->ended = xmp_play_buffer(p->xmp, out, frames * 4, p->loops ? 0 : 1) < 0;
        return;
    }
    if (p->step == 65536) {
        const int n = stb_vorbis_get_samples_short_interleaved(p->ogg, 2, out, frames * 2);
        if (n < frames) {
            if (p->loops) {
                stb_vorbis_seek_start(p->ogg);
            } else {
                p->ended = true;
            }
        }
        return;
    }
    for (int i = 0; i < frames; i++) {
        for (p->at += p->step; p->at >= 65536; p->at -= 65536) {
            memcpy(p->last, p->next, sizeof(p->last));
            ogg_frame(p, p->next);
        }
        for (int c = 0; c < 2; c++) {
            out[2 * i + c] = (int16_t)(p->last[c] + (((p->next[c] - p->last[c]) * (int32_t)(p->at >> 2)) >> 14));
        }
    }
}

static void fill(int16_t* out, int frames) {
    static int16_t music[BLOCK * 2];
    static int32_t sum[BLOCK * 2];
    int16_t* const all   = out;
    const int      total = frames;
    const uint32_t start = sxp_micros();
    sxp_audio_lock();
    while (frames > 0) {
        const int n = frames < BLOCK ? frames : BLOCK;
        play_piece(playing, music, n);
        // The Ogg files are mastered 3 dB louder than the modules come out.
        const int part = playing != NULL && playing->ogg != NULL ? 17 : 24;  // of 32
        for (int i = 0; i < 2 * n; i++) {
            sum[i] = music[i] * part / 32;
        }
        for (int c = 0; c < CHANNELS; c++) {
            channel_t* const h = &channels[c];
            for (int i = 0; h->chunk != NULL && i < n; i++) {
                const uint32_t at = (uint32_t)(h->at >> 32);
                if (at + 1 >= h->chunk->count) {
                    h->chunk = NULL;
                    break;
                }
                const int32_t between = (int32_t)((uint32_t)h->at >> 24);
                const int32_t v = (h->chunk->samples[at] * (256 - between) + h->chunk->samples[at + 1] * between) >> 8;
                sum[2 * i] += (v * h->left) >> 8;
                sum[2 * i + 1] += (v * h->right) >> 8;
                h->at += h->step;
            }
        }
        for (int i = 0; i < 2 * n; i++) {
            out[i] = clip(sum[i]);
        }
        out += 2 * n;
        frames -= n;
    }
    sxp_audio_unlock();
    sx_count_mix(sxp_micros() - start, all, total);
}

int Mix_OpenAudio(int frequency, Uint16 format, int count, int chunksize) {
    (void)frequency;
    (void)format;
    (void)count;
    (void)chunksize;
    return sxp_audio_start(fill) ? 0 : -1;
}

void Mix_CloseAudio(void) {
    Mix_HaltMusic();
}

int Mix_AllocateChannels(int count) {
    return count == CHANNELS ? count : -1;
}

int Mix_ReserveChannels(int count) {
    reserved = count;
    return count;
}

int Mix_SetPanning(int channel, Uint8 left, Uint8 right) {
    channels[channel].left  = left + 1;
    channels[channel].right = right + 1;
    return 1;
}

// Effects

static uint32_t le32(const uint8_t* p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

Mix_Chunk* Mix_LoadWAV(const char* file) {
    size_t     size;
    uint8_t*   d     = sx_file_read(file, &size);
    Mix_Chunk* chunk = NULL;
    uint32_t   sides = 0, rate = 0, bits = 0;
    if (d == NULL || size < 12 || memcmp(d, "RIFF", 4) != 0 || memcmp(d + 8, "WAVE", 4) != 0) {
        free(d);
        return NULL;
    }
    for (size_t at = 12; at + 8 <= size;) {
        const uint8_t* p = d + at;
        size_t         n = le32(p + 4);
        n                = n > size - at - 8 ? size - at - 8 : n;
        if (memcmp(p, "fmt ", 4) == 0 && n >= 16) {
            sides = p[10];
            rate  = le32(p + 12);
            bits  = p[22];
        } else if (memcmp(p, "data", 4) == 0 && sides != 0 && (bits == 8 || bits == 16)) {
            const uint32_t count = (uint32_t)(n / (sides * bits / 8));
            chunk                = malloc(sizeof(*chunk) + ((size_t)count + 1) * 2);
            if (chunk == NULL) {
                break;
            }
            chunk->count = count;
            chunk->rate  = rate;
            for (uint32_t i = 0; i < count; i++) {
                int32_t v = 0;
                for (uint32_t s = 0; s < sides; s++) {
                    const uint8_t* q = p + 8 + (i * sides + s) * (bits / 8);
                    v += bits == 8 ? (q[0] - 128) * 256 : (int16_t)(q[0] | q[1] << 8);
                }
                chunk->samples[i] = (int16_t)(v / (int32_t)sides);
            }
            break;
        }
        at += 8 + n + (n & 1);
    }
    free(d);
    return chunk;
}

void Mix_FreeChunk(Mix_Chunk* chunk) {
    sxp_audio_lock();
    for (int c = 0; c < CHANNELS; c++) {
        if (channels[c].chunk == chunk) {
            channels[c].chunk = NULL;
        }
    }
    sxp_audio_unlock();
    free(chunk);
}

int Mix_PlayChannel(int channel, Mix_Chunk* chunk, int loops) {
    (void)loops;  // the engine repeats no effect
    if (chunk == NULL) {
        return -1;
    }
    sxp_audio_lock();
    if (channel < 0) {
        for (int c = reserved; c < CHANNELS && channel < 0; c++) {
            if (channels[c].chunk == NULL) {
                channel = c;
            }
        }
        if (channel >= 0) {
            channels[channel].left = channels[channel].right = 256;
        }
    }
    if (channel >= 0) {
        channels[channel].chunk = chunk;
        channels[channel].at    = 0;
        channels[channel].step  = ((uint64_t)chunk->rate << 32) / SXP_AUDIO_RATE;
    }
    sxp_audio_unlock();
    return channel;
}

// Music

static void free_piece(piece_t* p) {
    if (p == NULL) {
        return;
    }
    if (p->xmp != NULL) {
        xmp_end_player(p->xmp);
        xmp_release_module(p->xmp);
        xmp_free_context(p->xmp);
    }
    if (p->ogg != NULL) {
        stb_vorbis_close(p->ogg);
    }
    free(p->file);
    free(p);
}

static piece_t* load_piece(const char* name, bool loops) {
    size_t   size;
    uint8_t* d = sx_file_read(name, &size);
    piece_t* p = d != NULL ? calloc(1, sizeof(*p)) : NULL;
    if (p == NULL) {
        free(d);
        return NULL;
    }
    p->loops = loops;
    if (size > 4 && memcmp(d, "OggS", 4) == 0) {
        int error;
        p->file = d;
        p->ogg  = stb_vorbis_open_memory(d, (int)size, &error, NULL);
        if (p->ogg == NULL) {
            free_piece(p);
            return NULL;
        }
        p->step = (uint32_t)(((uint64_t)stb_vorbis_get_info(p->ogg).sample_rate << 16) / SXP_AUDIO_RATE);
        return p;
    }
    p->xmp = xmp_create_context();
    if (p->xmp == NULL || xmp_load_module_from_memory(p->xmp, d, (long)size) != 0) {
        xmp_free_context(p->xmp);
        free(d);
        free(p);
        return NULL;
    }
    free(d);
    // The two sides of an Amiga, half as far apart.
    xmp_set_player(p->xmp, XMP_PLAYER_DEFPAN, 50);
    if (xmp_start_player(p->xmp, SXP_AUDIO_RATE, 0) != 0) {
        xmp_release_module(p->xmp);
        xmp_free_context(p->xmp);
        free(p);
        return NULL;
    }
    xmp_set_player(p->xmp, XMP_PLAYER_INTERP, XMP_INTERP_LINEAR);
    xmp_set_player(p->xmp, XMP_PLAYER_MIX, 50);
    return p;
}

// Plays the piece of request number `turn`, unless a newer one came.
static void exchange(piece_t* p, unsigned turn) {
    sxp_audio_lock();
    piece_t* old = p;
    if (turn == atomic_load(&wanted)) {
        old     = playing;
        playing = p;
    }
    sxp_audio_unlock();
    free_piece(old);
}

static void loader(void) {
    for (;;) {
        char name[sizeof(wanted_name)];
        sxp_audio_lock();
        const unsigned turn  = atomic_load(&wanted);
        const bool     loops = wanted_loops;
        strcpy(name, wanted_name);
        sxp_audio_unlock();
        if (name[0] != '\0') {
            piece_t* p = load_piece(name, loops);
            if (p == NULL) {
                sxp_log(true, "A piece of music could not be read");
            }
            exchange(p, turn);
        }
        atomic_store(&loading, false);
        // A request between the look above and here has found the loader
        // busy, and waits for nobody.
        if (turn == atomic_load(&wanted) || atomic_exchange(&loading, true)) {
            return;
        }
    }
}

Mix_Music* Mix_LoadMUS(const char* file) {
    if (!sx_file_there(file)) {
        return NULL;
    }
    Mix_Music* m = malloc(sizeof(*m));
    if (m != NULL && (m->name = strdup(file)) == NULL) {
        free(m);
        m = NULL;
    }
    return m;
}

static void request(const char* name, bool loops) {
    sxp_audio_lock();
    snprintf(wanted_name, sizeof(wanted_name), "%s", name);
    wanted_loops = loops;
    atomic_fetch_add(&wanted, 1);
    sxp_audio_unlock();
}

int Mix_PlayMusic(Mix_Music* music, int loops) {
    if (music == NULL) {
        return -1;
    }
    // The piece before it plays on until this one is read.
    request(music->name, loops != 0);
    if (!atomic_exchange(&loading, true)) {
        sxp_background(loader);
    }
    return 0;
}

int Mix_HaltMusic(void) {
    request("", false);
    exchange(NULL, atomic_load(&wanted));
    return 0;
}
