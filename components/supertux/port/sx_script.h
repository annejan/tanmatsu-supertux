// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Input from a file, for a run with nobody at the keys: on a PC (host/) and
// on the badge (script.txt in the game's folder, in every build).
//
// A line is "<milliseconds> <what>". The time is since the game first asked
// for input, or, when it starts with a +, since the line before it was done:
// a level that takes long to load moves all that follows.
//   key <number>    down, and up 60 ms later: a USB keyboard's number (41
//                   Esc, 40 Enter, 44 space, 224 Ctrl, 79 right, 80 left,
//                   81 down, 82 up)
//   down <number>   a key goes down and stays down
//   up <number>
//   pad <buttons>   the gamepad's buttons (sx_pad.h), until the next line
//   mouse <x> <y>   how far the mouse moves
//   click <button>  1 left, 3 right
//   shot            keep the picture that is on the screen
//   bot <0 or 1>    a player that runs to the right and jumps (sx_bot.cpp)
//   kill, lives <n>, goto <column>, star <s>, fire, time <s>
//                   in a level (sx_test() in sx_engine.cpp)
//   quit            as the power button
//   end             stop the program
// Lines that start with # are comments.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "sx_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

// False when there is no such file or it has no lines.
bool sx_script_load(const char* path);
// The next event that is due. "shot" and "end" are kept for the calls below.
bool sx_script_poll(uint32_t now_ms, sxp_event_t* ev);
bool sx_script_take_shot(void);
bool sx_script_ended(void);

// The player of the "bot" line. The keys that it holds: SX_BOT_*.
enum { SX_BOT_RIGHT = 1, SX_BOT_LEFT = 2, SX_BOT_JUMP = 4, SX_BOT_FIRE = 8 };
int sx_bot_keys(uint32_t now_ms);

#ifdef __cplusplus
}
#endif
