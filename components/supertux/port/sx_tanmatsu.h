// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The badge below sx_platform.h.

#pragma once

#include <stdbool.h>

#define SX_SLUG "com.annejan.supertux"
#define SX_SD   "/sd"
// The player's own: settings, saves, levels. Also script.txt, for tests.
#define SX_DIR    SX_SD "/supertux"
#define SX_RECORD SX_DIR "/record.txt"

// The display, for the texts too. False: nothing can be shown.
bool sx_tanmatsu_display(void);
void sx_tanmatsu_text(const char* message, const char* footer);
// Shows a text until a key goes down, then starts the launcher.
void sx_tanmatsu_fatal(const char* message) __attribute__((noreturn));
// Starts the game. The pack is open.
void sx_tanmatsu_start(void);
// The power button.
void sx_tanmatsu_leave(void);
