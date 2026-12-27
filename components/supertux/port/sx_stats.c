// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "sx_stats.h"

#include <stdatomic.h>

static atomic_uint frames, game, render, render_max, present, commands, mix, mix_worst, mix_frames, mix_peak;

static void most(atomic_uint* v, unsigned now) {
    if (now > atomic_load(v)) {
        atomic_store(v, now);
    }
}

void sx_count_frame(uint32_t game_us, uint32_t render_us, uint32_t present_us, uint32_t count) {
    atomic_fetch_add(&frames, 1);
    atomic_fetch_add(&game, game_us);
    atomic_fetch_add(&render, render_us);
    atomic_fetch_add(&present, present_us);
    atomic_fetch_add(&commands, count);
    most(&render_max, render_us);
}

void sx_count_mix(uint32_t us, const int16_t* samples, int count) {
    int peak = 0;
    for (int i = 0; i < 2 * count; i++) {
        const int v = samples[i] < 0 ? -samples[i] : samples[i];
        peak        = v > peak ? v : peak;
    }
    atomic_fetch_add(&mix_frames, (unsigned)count);
    atomic_fetch_add(&mix, us);
    most(&mix_peak, (unsigned)peak);
    most(&mix_worst, us);
}

void sx_take_stats(sx_stats_t* out) {
    out->frames     = atomic_exchange(&frames, 0);
    out->game_us    = atomic_exchange(&game, 0);
    out->render_us  = atomic_exchange(&render, 0);
    out->render_max = atomic_exchange(&render_max, 0);
    out->present_us = atomic_exchange(&present, 0);
    out->commands   = atomic_exchange(&commands, 0);
    out->mix_us     = atomic_exchange(&mix, 0);
    out->mix_worst  = atomic_exchange(&mix_worst, 0);
    out->mix_frames = atomic_exchange(&mix_frames, 0);
    out->mix_peak   = atomic_exchange(&mix_peak, 0);
}
