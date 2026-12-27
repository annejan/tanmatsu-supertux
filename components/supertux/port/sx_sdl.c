// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// SDL 1.2's events and time for the engine. The gamepad becomes keys: the
// engine takes one gamepad, at its start, and knows neither a D-pad that can
// be let go of nor a pad that is plugged in later.

#include <SDL.h>
#include <stdlib.h>
#include <string.h>

#include "sx_app.h"
#include "sx_pad.h"
#include "sx_platform.h"

static Uint8  down[SDLK_LAST];
static SDLMod mods;

#define SHIFTS 3  // SDL's bits for the two shift keys

// Events

#define QUEUE 64
static SDL_Event queue[QUEUE];
static unsigned  head, count;

static void push(const SDL_Event* e) {
    if (count < QUEUE) {
        queue[(head + count++) % QUEUE] = *e;
    }
}

static struct {
    int    delay, interval;  // 0: only in a menu
    int    key;
    Uint32 next;
} repeat;

static Uint16 letter(int key) {
    if (key < 32 || key > 126) {
        return key == SDLK_RETURN || key == SDLK_BACKSPACE || key == SDLK_TAB || key == SDLK_ESCAPE ? (Uint16)key : 0;
    }
    if ((mods & SHIFTS) == 0) {
        return (Uint16)key;
    }
    if (key >= 'a' && key <= 'z') {
        return (Uint16)(key - 32);
    }
    static const char plain[] = "1234567890-=[]\\;'`,./", shifted[] = "!@#$%^&*()_+{}|:\"~<>?";
    const char*       at = strchr(plain, key);
    return at != NULL ? (Uint16)shifted[at - plain] : (Uint16)key;
}

static void key_event(int key, bool pressed) {
    if (key <= 0 || key >= SDLK_LAST) {
        return;
    }
    down[key] = pressed;
    if (key == SDLK_LSHIFT || key == SDLK_RSHIFT) {
        const int bit = key == SDLK_LSHIFT ? 1 : 2;
        mods          = pressed ? mods | bit : mods & ~bit;
    }
    SDL_Event e;
    memset(&e, 0, sizeof(e));
    e.key.type           = pressed ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.state          = pressed;
    e.key.keysym.sym     = (SDLKey)key;
    e.key.keysym.mod     = mods;
    e.key.keysym.unicode = letter(key);
    push(&e);
    if (pressed) {
        repeat.key  = key;
        repeat.next = sxp_ticks_ms() + (Uint32)(repeat.delay != 0 ? repeat.delay : SDL_DEFAULT_REPEAT_DELAY);
    } else if (repeat.key == key) {
        repeat.key = 0;
    }
}

// A key that is held moves on through a menu, and scrolls a text.
static void repeat_key(void) {
    if (repeat.key < SDLK_UP || repeat.key > SDLK_LEFT || (repeat.delay == 0 && sx_where() != SX_IN_MENU)) {
        return;
    }
    const Uint32 now = sxp_ticks_ms();
    if ((Sint32)(now - repeat.next) >= 0) {
        const int key = repeat.key;
        key_event(key, true);
        repeat.next = now + SDL_DEFAULT_REPEAT_INTERVAL;
    }
}

// A USB keyboard's number for a key to SDL 1.2's.
static int sym_of(uint32_t usb) {
    if (usb >= 4 && usb <= 29) {
        return 'a' + (int)usb - 4;
    }
    if (usb >= 30 && usb <= 38) {
        return '1' + (int)usb - 30;
    }
    static const struct {
        Uint8  usb;
        Uint16 sym;
    } rest[] = {
        {39, '0'},          {40, SDLK_RETURN},   {41, SDLK_ESCAPE}, {42, SDLK_BACKSPACE}, {43, SDLK_TAB},
        {44, SDLK_SPACE},   {45, '-'},           {46, '='},         {47, '['},            {48, ']'},
        {49, '\\'},         {51, ';'},           {52, '\''},        {53, '`'},            {54, ','},
        {55, '.'},          {56, '/'},           {57, SDLK_CAPSLOCK}, {73, SDLK_INSERT},  {74, SDLK_HOME},
        {75, SDLK_PAGEUP},  {76, SDLK_DELETE},   {77, SDLK_END},    {78, SDLK_PAGEDOWN},  {79, SDLK_RIGHT},
        {80, SDLK_LEFT},    {81, SDLK_DOWN},     {82, SDLK_UP},     {88, SDLK_RETURN},    {224, SDLK_LCTRL},
        {225, SDLK_LSHIFT}, {226, SDLK_LALT},    {228, SDLK_RCTRL}, {229, SDLK_RSHIFT},   {230, SDLK_RALT},
    };
    if (usb >= 58 && usb <= 69) {
        return SDLK_F1 + (int)usb - 58;
    }
    for (unsigned i = 0; i < sizeof(rest) / sizeof(rest[0]); i++) {
        if (rest[i].usb == usb) {
            return rest[i].sym;
        }
    }
    return 0;
}

const char* SDL_GetKeyName(int key) {
    static char name[8];
    if (key > 32 && key < 127) {
        name[0] = (char)(key >= 'a' && key <= 'z' ? key - 32 : key);
        name[1] = '\0';
        return name;
    }
    if (key >= SDLK_F1 && key < SDLK_F1 + 12) {
        const int n = key - SDLK_F1 + 1;
        name[0]     = 'F';
        name[1]     = (char)(n >= 10 ? '1' : '0' + n);
        name[2]     = (char)(n >= 10 ? '0' + n - 10 : '\0');
        name[3]     = '\0';
        return name;
    }
    switch (key) {
        case SDLK_BACKSPACE: return "Backspace";
        case SDLK_TAB: return "Tab";
        case SDLK_DELETE: return "Delete";
        case SDLK_INSERT: return "Insert";
        case SDLK_HOME: return "Home";
        case SDLK_END: return "End";
        case SDLK_PAGEUP: return "Page Up";
        case SDLK_PAGEDOWN: return "Page Down";
        case SDLK_CAPSLOCK: return "Caps Lock";
        default: return "?";
    }
}

// The gamepad

static int pad_key(int button, int where) {
    if (button == SX_PAD_START || button == SX_PAD_BACK) {
        return SDLK_ESCAPE;
    }
    if (where == SX_IN_LEVEL) {
        switch (button) {
            case SX_PAD_LEFT: return sx_key_left();
            case SX_PAD_RIGHT: return sx_key_right();
            case SX_PAD_DOWN: return sx_key_duck();
            case SX_PAD_UP: return 0;
            case SX_PAD_A:
            case SX_PAD_Y: return sx_key_jump();
            default: return sx_key_fire();
        }
    }
    switch (button) {
        case SX_PAD_LEFT: return SDLK_LEFT;
        case SX_PAD_RIGHT: return SDLK_RIGHT;
        case SX_PAD_DOWN: return SDLK_DOWN;
        case SX_PAD_UP: return SDLK_UP;
        case SX_PAD_B: return where == SX_IN_MAP ? SDLK_RETURN : SDLK_ESCAPE;
        default: return SDLK_RETURN;
    }
}

static void pad_event(uint32_t buttons) {
    // What a button became when it went down: that key goes up with it, also
    // when a menu opened in between. Two buttons can hold one key.
    static int      keys[14];
    static uint32_t was;
    const uint32_t  changed = was ^ buttons;
    was                     = buttons;
    for (int i = 0; i < 14; i++) {
        if ((changed & 1u << i) == 0) {
            continue;
        }
        const bool pressed = (buttons & 1u << i) != 0;
        const int  key     = pressed ? pad_key(1 << i, sx_where()) : keys[i];
        bool       other   = false;
        for (int j = 0; j < 14; j++) {
            other = other || (j != i && keys[j] == key);
        }
        keys[i] = pressed ? key : 0;
        if (key != 0 && !other) {
            key_event(key, pressed);
        }
    }
}

// The mouse

static int  mouse_x = SXP_MAX_W / 2, mouse_y = SXP_MAX_H / 2;
static int  mouse_buttons;
static bool mouse_shown;

bool sx_mouse_shown(void) {
    return mouse_shown;
}

static void mouse_event(const sxp_event_t* ev) {
    SDL_Event e;
    memset(&e, 0, sizeof(e));
    if (ev->type == SXP_MOUSE_MOVE) {
        // A mouse that only lies there reports a step now and then. That must
        // not move the choice of a player at the keys: a pointer that does
        // not show takes a real movement.
        static int    steps;
        static Uint32 last;
        const Uint32  now = sxp_ticks_ms();
        steps             = now - last > 300 ? 0 : steps;
        last              = now;
        steps += abs(ev->x) + abs(ev->y);
        if (!mouse_shown && steps < 12) {
            return;
        }
        const int w = sx_wide ? SXP_MAX_W : 640;
        mouse_x += ev->x;
        mouse_y += ev->y;
        mouse_x       = mouse_x < 0 ? 0 : (mouse_x >= w ? w - 1 : mouse_x);
        mouse_y       = mouse_y < 0 ? 0 : (mouse_y >= SXP_MAX_H ? SXP_MAX_H - 1 : mouse_y);
        mouse_shown   = true;
        e.motion.type = SDL_MOUSEMOTION;
        e.motion.x    = (Uint16)mouse_x;
        e.motion.y    = (Uint16)mouse_y;
        push(&e);
        return;
    }
    const bool pressed = ev->type == SXP_MOUSE_DOWN;
    if (ev->code == 3) {
        key_event(SDLK_ESCAPE, pressed);
        return;
    }
    mouse_buttons   = pressed ? mouse_buttons | SDL_BUTTON(ev->code) : mouse_buttons & ~SDL_BUTTON(ev->code);
    e.button.type   = pressed ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
    e.button.button = (Uint8)ev->code;
    e.button.state  = pressed;
    e.button.x      = (Uint16)mouse_x;
    e.button.y      = (Uint16)mouse_y;
    push(&e);
}

Uint8 SDL_GetMouseState(int* x, int* y) {
    *x = mouse_x;
    *y = mouse_y;
    return (Uint8)mouse_buttons;
}

int SDL_PollEvent(SDL_Event* event) {
    sxp_event_t ev;
    while (count < QUEUE / 2 && sxp_poll(&ev)) {
        switch (ev.type) {
            case SXP_KEY_DOWN:
                mouse_shown = false;
                if (ev.code == 62 || ev.code == 68) {  // F5, or F11
                    sx_set_wide(!sx_wide);
                    break;
                }
                key_event(sym_of(ev.code), true);
                break;
            case SXP_KEY_UP:
                key_event(sym_of(ev.code), false);
                break;
            case SXP_PAD:
                mouse_shown = false;
                pad_event(ev.code);
                break;
            case SXP_MOUSE_MOVE:
            case SXP_MOUSE_DOWN:
            case SXP_MOUSE_UP:
                mouse_event(&ev);
                break;
            case SXP_QUIT:
                sx_quit();
            default:
                break;
        }
    }
    repeat_key();
    if (count == 0) {
        return 0;
    }
    *event = queue[head];
    head   = (head + 1) % QUEUE;
    count--;
    return 1;
}

int SDL_EnableKeyRepeat(int delay, int interval) {
    repeat.delay    = delay;
    repeat.interval = interval;
    return 0;
}

Uint8* SDL_GetKeyState(int* numkeys) {
    if (numkeys != NULL) {
        *numkeys = SDLK_LAST;
    }
    return down;
}

SDLMod SDL_GetModState(void) {
    return mods;
}

Uint32 SDL_GetTicks(void) {
    return sxp_ticks_ms();
}

void SDL_Delay(Uint32 ms) {
    sxp_delay_ms(ms);
}
