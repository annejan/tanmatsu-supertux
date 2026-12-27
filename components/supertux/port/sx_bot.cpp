// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A simple player for tests: it runs to the right, and jumps over holes,
// walls and the bad guys. When it is stuck it takes some steps back.

#include <math.h>

#include "badguy.h"
#include "gameloop.h"
#include "level.h"
#include "player.h"
#include "sx_script.h"
#include "tile.h"
#include "world.h"

static bool solid(const Level* level, int x, int y) {
    const Tile* t = TileManager::instance()->get(level->get_tile_at(x, y));
    return t != 0 && t->solid;
}

int sx_bot_keys(uint32_t now) {
    static uint32_t jump_until, back_until, moved_at;
    static float    most;
    static World*   last_world;
    World*          world = World::current();
    Player*         tux   = world->get_tux();
    const Level*    level = world->get_level();
    if (world != last_world || fabsf(tux->base.x - most) > 24) {
        last_world = world;
        most       = tux->base.x;
        moved_at   = now;
    }
    if (tux->dying) {
        return 0;
    }
    if (now - moved_at > 1500) {
        back_until = now + 700;
        moved_at   = now;
    }
    const int  x = (int)(tux->base.x + 16) / 32, feet = (int)(tux->base.y + tux->base.height + 4) / 32;
    bool       jump   = false;
    const bool ground = tux->on_ground();
    if (ground) {
        const bool hole = !solid(level, x + 1, feet) && !solid(level, x + 1, feet + 1) && !solid(level, x + 1, feet + 2);
        const bool wall = solid(level, x + 1, feet - 1) || solid(level, x + 2, feet - 1) || solid(level, x + 1, feet - 2);
        jump            = hole || wall;
        for (World::BadGuys::iterator i = world->bad_guys.begin(); i != world->bad_guys.end() && !jump; ++i) {
            const BadGuy* b     = *i;
            const float   ahead = b->base.x - tux->base.x;
            jump = !b->dying && ahead > 0 && ahead < 110 && fabsf(b->base.y - tux->base.y) < 80;
        }
    }
    if (jump && now >= jump_until + 60) {
        jump_until = now + 450;
    }
    int keys = now < back_until ? SX_BOT_LEFT : SX_BOT_RIGHT;
    if (now < jump_until) {
        keys |= SX_BOT_JUMP;
    }
    if (tux->got_coffee ? (now / 250) % 2 : true) {
        keys |= SX_BOT_FIRE;
    }
    return keys;
}
