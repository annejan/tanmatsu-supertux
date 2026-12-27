// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The port's side of the engine, as the changed engine files call it
// (sources.cmake), and what the port asks the engine.

#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Which part of the game reads the input: the gamepad's buttons differ.
enum { SX_IN_TEXT, SX_IN_MENU, SX_IN_LEVEL, SX_IN_MAP };
extern int sx_reader;  // the last one of the three that is not a menu
int        sx_where(void);
// The keys that the player chose, as SDL keysyms.
int sx_key_jump(void);
int sx_key_duck(void);
int sx_key_left(void);
int sx_key_right(void);
int sx_key_fire(void);

// The settings that the engine does not have, kept in its file.
extern int  sx_volume;     // 0 to 100
extern bool sx_wide;       // 800x480; or 640x480 as in 2005
void        sx_set_wide(bool wide);
void        sx_settings_changed(void);  // after a picture: saves what changed

// Runs the game, and leaves the program by sxp_exit().
void sx_run(void) __attribute__((noreturn));
// The power button: saves, and leaves.
void sx_quit(void) __attribute__((noreturn));
void sx_stop(int status) __attribute__((noreturn));  // exit() of the engine
void sx_fail(const char* reason, const char* details) __attribute__((noreturn));

// Shows a text on the screen and waits for nothing.
void sx_message(const char* text, const char* footer);

// For a run with nobody there (sx_script.h).
void sx_test(const char* what, int number);

#ifdef __cplusplus
}
#endif
