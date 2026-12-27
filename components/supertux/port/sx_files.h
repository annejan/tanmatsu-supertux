// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The game's files. The data is one zip file without compression (the pack);
// a name in it starts with SX_DATA "/". A level or world map in the player's
// own folder goes before one in the pack. A file that the game writes takes
// the place of the old one only when it is whole.

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SX_DATA "data"

// False when there is no such file or it is not a whole pack.
bool sx_pack_open(const char* path);

// A whole file, for free(), with a zero behind it. NULL: not there.
uint8_t* sx_file_read(const char* name, size_t* size);
bool     sx_file_there(const char* name);

// The names in a folder of the pack and of the player's own: files, or
// folders that hold a file called `with`. Each name once.
void sx_file_list(const char* folder, bool folders, const char* with, void (*found)(const char* name, void* ctx),
                  void* ctx);

// In the place of fopen() and fclose() in the engine.
FILE* sx_fopen(const char* name, const char* mode);
int   sx_fclose(FILE* f);

// Finishes a write that a power cut stopped between its last two steps.
void sx_file_recover(const char* path);

#ifdef __cplusplus
}
#endif
