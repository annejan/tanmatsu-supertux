// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "sx_script.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sx_app.h"
#include "sx_draw.h"

typedef struct {
    uint32_t ms;
    bool     after;  // ms counts from the line before it
    int      a, b;
    char     what[8];
} line_t;

static line_t*  lines;
static size_t   count, next;
static bool     shot, ended, bot;
static uint32_t release_key, release_at;
static int      bot_held;

bool sx_script_load(const char* path) {
    FILE* f = fopen(path, "r");
    if (f == NULL) {
        return false;
    }
    char     text[160];
    size_t   room = 0;
    while (fgets(text, sizeof(text), f) != NULL) {
        line_t   l  = {0};
        unsigned ms = 0;
        if (text[0] == '#' || sscanf(text, "%u %7s %d %d", &ms, l.what, &l.a, &l.b) < 2) {
            continue;
        }
        l.ms    = ms;
        l.after = text[0] == '+';
        if (count == room) {
            room         = room ? room * 2 : 64;
            line_t* more = realloc(lines, room * sizeof(*lines));
            if (more == NULL) {
                break;
            }
            lines = more;
        }
        lines[count++] = l;
    }
    fclose(f);
    return count > 0;
}

static bool bot_event(uint32_t now_ms, sxp_event_t* ev) {
    static const uint32_t keys[4] = {79, 80, 44, 224};
    const int             wanted  = bot && sx_where() == SX_IN_LEVEL ? sx_bot_keys(now_ms) : 0;
    for (int i = 0; i < 4; i++) {
        const int bit = 1 << i;
        if ((wanted ^ bot_held) & bit) {
            *ev = (sxp_event_t){.type = wanted & bit ? SXP_KEY_DOWN : SXP_KEY_UP, .code = keys[i]};
            bot_held ^= bit;
            return true;
        }
    }
    return false;
}

static uint32_t first_poll, line_ran;

static bool due(uint32_t now_ms) {
    const line_t* l = &lines[next];
    return now_ms - (l->after ? line_ran : first_poll) >= l->ms;
}

bool sx_script_poll(uint32_t now_ms, sxp_event_t* ev) {
    if (first_poll == 0) {
        first_poll = line_ran = now_ms | 1;
        return false;
    }
    if (release_key != 0 && (int32_t)(now_ms - release_at) >= 0) {
        *ev         = (sxp_event_t){.type = SXP_KEY_UP, .code = release_key};
        release_key = 0;
        return true;
    }
    static bool click;
    if (click) {
        *ev   = (sxp_event_t){.type = SXP_MOUSE_UP, .code = (uint32_t)lines[next - 1].a};
        click = false;
        return true;
    }
    while (release_key == 0 && next < count && due(now_ms)) {
        const line_t* l = &lines[next++];
        line_ran        = now_ms;
        *ev             = (sxp_event_t){.type = SXP_NONE, .code = (uint32_t)l->a, .x = l->a, .y = l->b};
        if (strcmp(l->what, "key") == 0) {
            ev->type    = SXP_KEY_DOWN;
            release_key = ev->code;
            release_at  = now_ms + 60;
        } else if (strcmp(l->what, "down") == 0) {
            ev->type = SXP_KEY_DOWN;
        } else if (strcmp(l->what, "up") == 0) {
            ev->type = SXP_KEY_UP;
        } else if (strcmp(l->what, "pad") == 0) {
            ev->type = SXP_PAD;
        } else if (strcmp(l->what, "mouse") == 0) {
            ev->type = SXP_MOUSE_MOVE;
        } else if (strcmp(l->what, "click") == 0) {
            ev->type = SXP_MOUSE_DOWN;
            click    = true;
        } else if (strcmp(l->what, "quit") == 0) {
            ev->type = SXP_QUIT;
        } else if (strcmp(l->what, "shot") == 0) {
            shot = true;
            return false;  // of the picture before the next line's event
        } else if (strcmp(l->what, "end") == 0) {
            ended = true;
        } else if (strcmp(l->what, "direct") == 0) {
            sx_draw_direct(l->a != 0);
        } else if (strcmp(l->what, "bot") == 0) {
            bot = l->a != 0;
        } else {
            sx_test(l->what, l->a);
        }
        if (ev->type != SXP_NONE) {
            return true;
        }
    }
    return bot_event(now_ms, ev);
}

bool sx_script_take_shot(void) {
    const bool s = shot;
    shot         = false;
    return s;
}

bool sx_script_ended(void) {
    return ended;
}
