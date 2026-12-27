// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The port's side of the engine: its start and end, the settings, and what
// the changed engine files call.

#include "sx_engine.h"

#include "configfile.h"
#include "defines.h"
#include "gameloop.h"
#include "globals.h"
#include "level.h"
#include "menu.h"
#include "player.h"
#include "setup.h"
#include "sound.h"
#include "sx_app.h"
#include "sx_draw.h"
#include "sx_files.h"
#include "sx_platform.h"
#include "world.h"
#include "worldmap.h"

int main_of_supertux(int argc, char* argv[]);

int  sx_reader = SX_IN_TEXT;
int  sx_volume = 70;
bool sx_wide   = true;

WorldMapNS::WorldMap* sx_map;

int sx_where(void) {
    return Menu::current() != 0 ? SX_IN_MENU : sx_reader;
}

int sx_key_jump(void) {
    return keymap.jump;
}
int sx_key_duck(void) {
    return keymap.duck;
}
int sx_key_left(void) {
    return keymap.left;
}
int sx_key_right(void) {
    return keymap.right;
}
int sx_key_fire(void) {
    return keymap.fire;
}

// Files, in the place of the engine's own (setup.cpp)

int faccessible(const char* filename) {
    return sx_file_there(filename);
}

static void add_name(const char* name, void* ctx) {
    string_list_add_item((string_list_type*)ctx, name);
}

string_list_type dsubdirs(const char* rel_path, const char* expected_file) {
    string_list_type list;
    string_list_init(&list);
    sx_file_list(rel_path, true, expected_file, add_name, &list);
    return list;
}

struct wanted_t {
    string_list_type* list;
    const char*       part;
};

static void add_wanted(const char* name, void* ctx) {
    wanted_t* w = (wanted_t*)ctx;
    if (strstr(name, w->part) != NULL) {
        string_list_add_item(w->list, name);
    }
}

string_list_type dfiles(const char* rel_path, const char* glob, const char*) {
    string_list_type list;
    string_list_init(&list);
    wanted_t w = {&list, glob};
    sx_file_list(rel_path, false, NULL, add_wanted, &w);
    return list;
}

std::string sx_level_title(const std::string& file, const char* otherwise) {
    std::string title = otherwise;
    char*       text  = (char*)sx_file_read(file.c_str(), NULL);
    if (text == NULL) {
        return title;
    }
    // The levels keep it in the first lines, before the tiles.
    const char* p = strstr(text, "(name");
    if (p != NULL && (p[5] == ' ' || p[5] == '\t' || p[5] == '\n')) {
        p += 5 + strspn(p + 5, " \t\r\n");
        if (*p == '"') {
            title.clear();
            for (p++; *p != '\0' && *p != '"'; p++) {
                if (*p == '\\' && p[1] != '\0') {
                    p++;
                }
                title += *p;
            }
        }
    }
    free(text);
    return title;
}

bool sx_brick_jumps(int column, int line) {
    const std::vector<BouncyBrick*>& bricks = World::current()->bouncy_bricks;
    for (size_t i = 0; i < bricks.size(); ++i) {
        if ((int)bricks[i]->base.x / 32 == column && (int)bricks[i]->base.y / 32 == line) {
            return true;
        }
    }
    return false;
}

// Settings

struct settings_t {
    bool sound, music, fps, wide;
    int  volume;
    int  jump, duck, left, right, fire;  // no PlayerKeymap: making one resets the player's keys
};

static settings_t saved;
static uint32_t   changed_at;

static settings_t settings_now() {
    settings_t s;
    memset((void*)&s, 0, sizeof(s));
    s.sound  = use_sound;
    s.music  = use_music;
    s.fps    = show_fps;
    s.wide   = sx_wide;
    s.volume = sx_volume;
    s.jump   = keymap.jump;
    s.duck   = keymap.duck;
    s.left   = keymap.left;
    s.right  = keymap.right;
    s.fire   = keymap.fire;
    return s;
}

static bool settings_differ() {
    const settings_t now = settings_now();
    return memcmp(&now, &saved, sizeof(now)) != 0;
}

static void settings_save() {
    if (settings_differ()) {
        saveconfig();
        saved = settings_now();
    }
}

void sx_settings_changed(void) {
    // Not in a level: a write takes some pictures' time.
    if (sx_where() == SX_IN_LEVEL || !settings_differ()) {
        changed_at = 0;
        return;
    }
    const uint32_t now = sxp_ticks_ms() | 1;
    if (changed_at == 0) {
        changed_at = now;
    } else if (now - changed_at > 1500) {
        settings_save();
        changed_at = 0;
    }
}

void sx_set_wide(bool wide) {
    static SDL_Surface the_screen;
    sx_wide      = wide;
    the_screen.w = wide ? SXP_MAX_W : 640;
    the_screen.h = SXP_MAX_H;
    screen       = &the_screen;
    sx_draw_size(screen->w, screen->h);
    if (options_menu != 0 && options_menu->item.size() != 0) {
        options_menu->get_item_by_id(MNID_FULLSCREEN).toggled = wide;
    }
}

void st_video_setup(void) {
    sx_set_wide(sx_wide);
}

// Start and end

void sx_run(void) {
    char  name[] = "supertux";
    char* argv[] = {name, NULL};
    char  path[300];
    static const char* const files[] = {"config", "save/slot1.stsg", "save/slot2.stsg", "save/slot3.stsg",
                                        "save/slot4.stsg", "save/slot5.stsg", "save/bonusisland1.stsg",
                                        "save/bonusisland2.stsg"};
    for (unsigned i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
        snprintf(path, sizeof(path), "%s/%s", sxp_save_dir(), files[i]);
        sx_file_recover(path);
    }
    datadir = SX_DATA;
    main_of_supertux(1, argv);
    sxp_exit(NULL);
}

// The engine calls this where it has read its settings.
void sx_settings_read() {
    saved = settings_now();
    sxp_audio_volume(sx_volume);
}

void sx_quit(void) {
    settings_save();
    // In a level nothing is lost that "Abort Level" would keep: the game is
    // saved after each level.
    if (sx_map != 0 && sx_reader == SX_IN_MAP && !sx_map->savegame_file.empty()) {
        sx_map->savegame(sx_map->savegame_file);
    }
    sxp_exit(NULL);
}

void sx_stop(int status) {
    settings_save();
    sxp_exit(status == 0 ? NULL : "The game stopped.");
}

void sx_fail(const char* reason, const char* details) {
    char text[300];
    snprintf(text, sizeof(text), "%s\n%s", reason, details);
    sxp_exit(text);
}

// Tests

void sx_test(const char* what, int number) {
    GameSession* session = GameSession::current();
    if (sx_reader != SX_IN_LEVEL || session == 0 || session->get_world() == 0) {
        return;
    }
    Player* tux = session->get_world()->get_tux();
    if (strcmp(what, "kill") == 0) {
        tux->kill(Player::KILL);
    } else if (strcmp(what, "lives") == 0) {
        player_status.lives = number;
    } else if (strcmp(what, "goto") == 0) {
        // To a column of the level, or so far before its end.
        const int column = number >= 0 ? number : session->get_level()->width + number;
        tux->base.x      = column * 32;
        tux->base.y      = 32;
        tux->old_base = tux->previous_base = tux->base;
    } else if (strcmp(what, "star") == 0) {
        tux->invincible_timer.start(number * 1000);
    } else if (strcmp(what, "fire") == 0) {
        tux->grow();
        tux->got_coffee = true;
    } else if (strcmp(what, "time") == 0) {
        session->time_left.start(number * 1000);
    }
}
