// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The panel driver's own three framebuffers, drawn into directly, and a flip
// that waits for the panel's refresh.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#define SX_PANEL_W 480  // the panel stands on its side
#define SX_PANEL_H 800

// Before anything is shown. False: the driver gives no buffers or no signal.
bool sx_panel_init(void);
// A buffer that is not on the screen and will not be.
uint16_t* sx_panel_free(void);
// Shows it at the next refresh. When the one before it did not get its
// refresh yet, waits for that: every picture is shown, for one at least.
void sx_panel_show(uint16_t* buffer);
// Waits until the last one is on the screen, at most `ms`.
void sx_panel_settle(uint32_t ms);

typedef struct {
    uint32_t shown;      // pictures
    uint32_t refreshes;  // of the panel, since the start
    uint32_t period_us;  // of a refresh
    uint32_t wait_us;    // in sx_panel_show(), for the refresh; since the last call
    uint32_t sync_us;    // in sx_panel_show(), to write the cache back; since the last call
} sx_panel_stats_t;
void sx_panel_stats(sx_panel_stats_t* out);
