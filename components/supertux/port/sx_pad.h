// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The gamepad's buttons, by their place on an Xbox pad. The stick counts as
// the D-pad. sx_sdl.c makes keys of them.

#pragma once

enum {
    SX_PAD_A     = 1 << 0,
    SX_PAD_B     = 1 << 1,
    SX_PAD_X     = 1 << 2,
    SX_PAD_Y     = 1 << 3,
    SX_PAD_START = 1 << 4,
    SX_PAD_BACK  = 1 << 5,
    SX_PAD_L     = 1 << 6,
    SX_PAD_R     = 1 << 7,
    SX_PAD_UP    = 1 << 10,
    SX_PAD_DOWN  = 1 << 11,
    SX_PAD_LEFT  = 1 << 12,
    SX_PAD_RIGHT = 1 << 13,
};
