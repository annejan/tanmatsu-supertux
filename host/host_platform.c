// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// sx_platform.h on a PC, without a window. The input comes from a script, a
// "shot" of it writes a PPM file, the sound goes to a raw file and never to
// a speaker, and the end prints how long a picture took.
//
//   sxhost <pack> <folder for saves and pictures> <seconds> [script]
//
// The script: port/sx_script.h.
// SXHOST_FAST=1: the clock is not the PC's but jumps over every wait, so a
// long run takes seconds and is the same each time. The sound is then made
// on the game's thread. SXHOST_THREADS=1: two threads draw, as on the badge.
// SXHOST_SUMS=1: a checksum of every picture.
// SXHOST_FRAME=<us>: with FAST, how long a picture takes on the clock.

#define _GNU_SOURCE
#include <malloc.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "sx_app.h"
#include "sx_files.h"
#include "sx_image.h"
#include "sx_platform.h"
#include "sx_script.h"
#include "sx_stats.h"
#include "sx_text.h"

static const char*      out_dir;
static uint32_t         run_ms = 10000, frame_us = 4000;
static bool             fast, sums, threads;
static size_t           heap_most;  // at a picture
static uint64_t         fast_us;
static uint16_t         buffer[SXP_MAX_W * SXP_MAX_H];
static int              shots, frames, shown_w, shown_h;
static uint64_t         mixed;
static sxp_audio_fill_t fill_fn;
static FILE*            sound;
static volatile bool    sound_on;
static pthread_t        sound_thread;
static pthread_mutex_t  audio_lock = PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP, file_lock = PTHREAD_MUTEX_INITIALIZER;

static uint64_t real_us(void) {
    static uint64_t first;
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    const uint64_t now = (uint64_t)t.tv_sec * 1000000 + (uint64_t)t.tv_nsec / 1000;
    if (first == 0) {
        first = now;
    }
    return now - first;
}

static uint64_t now_us(void) {
    return fast ? fast_us : real_us();
}

static void make_sound(void) {
    int16_t block[512 * 2];
    while (sound_on && mixed < now_us() * SXP_AUDIO_RATE / 1000000) {
        fill_fn(block, 512);
        if (sound != NULL) {
            fwrite(block, 4, 512, sound);
        }
        mixed += 512;
    }
}

static void* sound_main(void* arg) {
    (void)arg;
    while (sound_on) {
        make_sound();
        usleep(2000);
    }
    return NULL;
}

static void finish(void) {
    sx_stats_t       s;
    sx_image_stats_t i;
    sx_take_stats(&s);
    sx_image_stats(&i);
    const double n = s.frames ? s.frames : 1;
    printf("host: %d pictures in %u ms; %.0f things a picture\n", frames, sxp_ticks_ms(), s.commands / n);
    if (!fast) {
        printf("host: a picture: game %.0f us, drawing %.0f us, longest %u us\n", s.game_us / n, s.render_us / n,
               s.render_max);
        printf("host: the mixer %.2f ms a second of sound\n",
               s.mix_frames ? s.mix_us / 1000.0 / ((double)s.mix_frames / SXP_AUDIO_RATE) : 0.0);
    }
    printf("host: loudest sample %u; %u sprites of %zu KB (%zu KB idle), %u pictures decoded\n", s.mix_peak, i.sprites,
           i.bytes / 1024, i.idle_bytes / 1024, i.decoded);
    printf("host: the heap at most %zu KB at a picture; real time %.1f s\n", heap_most / 1024, (double)real_us() / 1e6);
    fflush(NULL);
    _exit(0);
}

uint16_t* sxp_picture(int w) {
    (void)w;
    return buffer;
}

uint32_t sxp_pace_us(void) {
    return 16667;
}

void* sxp_fast_memory(size_t bytes) {
    return aligned_alloc(128, bytes);
}

// The pixel of the picture as the player sees it.
static uint16_t pixel(int x, int y) {
    return buffer[x * SXP_MAX_H + SXP_MAX_H - 1 - y];
}

static void take_shot(void) {
    char name[512];
    snprintf(name, sizeof(name), "%s/shot%03d.ppm", out_dir, shots++);
    FILE* f = fopen(name, "wb");
    if (f != NULL) {
        fprintf(f, "P6\n%d %d\n255\n", shown_w, shown_h);
        for (int i = 0; i < shown_w * shown_h; i++) {
            const uint16_t p      = pixel(i % shown_w, i / shown_w);
            const uint8_t  rgb[3] = {(uint8_t)((p >> 11) * 255 / 31), (uint8_t)(((p >> 5) & 63) * 255 / 63),
                                     (uint8_t)((p & 31) * 255 / 31)};
            fwrite(rgb, 1, 3, f);
        }
        fclose(f);
    }
    printf("host: %u ms: %s\n", sxp_ticks_ms(), name);
}

void sxp_present(uint16_t* p, int w) {
    (void)p;
    const int h = SXP_MAX_H;
    frames++;
    if (fast) {
        fast_us += frame_us;
    }
    const struct mallinfo2 m = mallinfo2();
    if (m.uordblks + m.hblkhd > heap_most) {
        heap_most = m.uordblks + m.hblkhd;
    }
    if (sums) {
        uint32_t sum = 2166136261u;
        for (int i = 0; i < w * h; i++) {
            sum = (sum ^ pixel(i % w, i / w)) * 16777619u;
        }
        printf("sum %u %08x\n", sxp_ticks_ms(), sum);
    }
    shown_w = w;
    shown_h = h;
}

// Two threads that take the next strip, as the badge's two cores do.
static void (*job)(int, int);
static atomic_int job_next;
static int        job_count;

static void* work(void* arg) {
    for (int i; (i = atomic_fetch_add(&job_next, 1)) < job_count;) {
        job(i, arg != NULL);
    }
    return NULL;
}

void sxp_parallel(void (*fn)(int number, int worker), int count) {
    job       = fn;
    job_count = count;
    atomic_store(&job_next, 0);
    pthread_t other;
    const bool two = threads && pthread_create(&other, NULL, work, (void*)&job_next) == 0;
    work(NULL);
    if (two) {
        pthread_join(other, NULL);
    }
}

static void* background(void* fn) {
    ((void (*)(void))fn)();
    return NULL;
}

void sxp_background(void (*fn)(void)) {
    pthread_t t;
    if (fast || pthread_create(&t, NULL, background, (void*)fn) != 0) {
        fn();
    } else {
        pthread_detach(t);
    }
}

uint32_t sxp_ticks_ms(void) {
    return (uint32_t)(now_us() / 1000);
}

uint32_t sxp_micros(void) {
    return (uint32_t)now_us();
}

void sxp_delay_ms(uint32_t ms) {
    if (fast) {
        fast_us += (ms ? ms : 1) * 1000;
        if (sound_on) {
            make_sound();
        }
    } else {
        usleep(ms * 1000);
    }
}

bool sxp_poll(sxp_event_t* ev) {
    const uint32_t now = sxp_ticks_ms();
    if (now >= run_ms || sx_script_ended()) {
        finish();
    }
    const bool any = sx_script_poll(now, ev);
    if (sx_script_take_shot()) {
        take_shot();
    }
    return any;
}

bool sxp_audio_start(sxp_audio_fill_t fill) {
    char name[512];
    snprintf(name, sizeof(name), "%s/sound-44100-s16-stereo.raw", out_dir);
    sound    = getenv("SXHOST_SOUND") != NULL ? fopen(name, "wb") : NULL;
    fill_fn  = fill;
    sound_on = true;
    if (!fast) {
        pthread_create(&sound_thread, NULL, sound_main, NULL);
    }
    return true;
}

void sxp_audio_volume(int percent) {
    printf("host: volume %d\n", percent);
}

void sxp_audio_lock(void) {
    pthread_mutex_lock(&audio_lock);
}

void sxp_audio_unlock(void) {
    pthread_mutex_unlock(&audio_lock);
}

void sxp_file_lock(void) {
    pthread_mutex_lock(&file_lock);
}

void sxp_file_unlock(void) {
    pthread_mutex_unlock(&file_lock);
}

void sxp_log(bool error, const char* line) {
    printf("%s: %s\n", error ? "ERROR" : "port", line);
}

const char* sxp_save_dir(void) {
    return out_dir;
}

void sxp_exit(const char* why) {
    printf("host: the game ended: %s\n", why != NULL ? why : "as asked");
    if (why != NULL) {
        sx_text_screen(buffer, why, "Press any key to return to the launcher");
        shown_w = SXP_MAX_W;
        shown_h = SXP_MAX_H;
        take_shot();
    }
    finish();
    abort();
}

int main(int argc, char* argv[]) {
    if (argc < 4) {
        fprintf(stderr, "sxhost <pack> <folder for saves and pictures> <seconds> [script]\n");
        return 2;
    }
    fast    = getenv("SXHOST_FAST") != NULL;
    sums    = getenv("SXHOST_SUMS") != NULL;
    threads = getenv("SXHOST_THREADS") != NULL;
    if (getenv("SXHOST_FRAME") != NULL) {
        frame_us = (uint32_t)atoi(getenv("SXHOST_FRAME"));
    }
    real_us();
    out_dir = argv[2];
    mkdir(out_dir, 0777);
    run_ms = (uint32_t)(atof(argv[3]) * 1000);
    if (argc > 4 && !sx_script_load(argv[4])) {
        fprintf(stderr, "no script\n");
        return 2;
    }
    if (!sx_pack_open(argv[1])) {
        fprintf(stderr, "no pack\n");
        return 3;
    }
    sx_run();
}
