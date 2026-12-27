// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// What the changed files of the engine call (sources.cmake), in C++.

#pragma once

#include <string>

#include "globals.h"
#include "texture.h"

// For Surface's use_alpha: a font's shadow, black in the letters' shapes.
#define SX_SHADOW_ALPHA 2

// A level's background from its pixel `from` on, repeated over the width.
void sx_draw_background(Surface* s, int from);

// How much wider than 640 the picture is.
inline int sx_extra() {
    return screen->w - 640;
}

// The (name "...") of a level file, without reading all its tiles.
std::string sx_level_title(const std::string& file, const char* otherwise);

namespace WorldMapNS {
class WorldMap;
}
// The world map that is open, or 0.
extern WorldMapNS::WorldMap* sx_map;

// True for a brick that jumps: it is drawn by itself, and not in its place.
bool sx_brick_jumps(int column, int line);
