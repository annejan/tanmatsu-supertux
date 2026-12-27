// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The part of SDL 1.2 that SuperTux uses, on top of sx_platform.h. Not SDL:
// the names and numbers are its, the code (port/sx_sdl.c) is not.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint8_t  Uint8;
typedef int8_t   Sint8;
typedef uint16_t Uint16;
typedef int16_t  Sint16;
typedef uint32_t Uint32;
typedef int32_t  Sint32;

// The screen's size is all that the engine looks at.
typedef struct SDL_Surface {
    int w, h;
} SDL_Surface;

typedef struct {
    Sint16 x, y;
    Uint16 w, h;
} SDL_Rect;

typedef struct SDL_Joystick SDL_Joystick;

// A key's number is the letter on it. The rest is as in SDL 1.2, because the
// player's keys are saved as numbers.
typedef enum {
    SDLK_UNKNOWN   = 0,
    SDLK_BACKSPACE = 8,
    SDLK_TAB       = 9,
    SDLK_RETURN    = 13,
    SDLK_ESCAPE    = 27,
    SDLK_SPACE     = 32,
    SDLK_SLASH     = 47,
    SDLK_0         = 48,
    SDLK_9         = 57,
    SDLK_a         = 97,
    SDLK_f         = 102,
    SDLK_l         = 108,
    SDLK_p         = 112,
    SDLK_s         = 115,
    SDLK_z         = 122,
    SDLK_DELETE    = 127,
    SDLK_UP        = 273,
    SDLK_DOWN      = 274,
    SDLK_RIGHT     = 275,
    SDLK_LEFT      = 276,
    SDLK_INSERT    = 277,
    SDLK_HOME      = 278,
    SDLK_END       = 279,
    SDLK_PAGEUP    = 280,
    SDLK_PAGEDOWN  = 281,
    SDLK_F1        = 282,
    SDLK_CAPSLOCK  = 301,
    SDLK_RSHIFT    = 303,
    SDLK_LSHIFT    = 304,
    SDLK_RCTRL     = 305,
    SDLK_LCTRL     = 306,
    SDLK_RALT      = 307,
    SDLK_LALT      = 308,
    SDLK_LAST      = 323,
} SDLKey;

typedef int SDLMod;

typedef struct {
    Uint8  scancode;
    SDLKey sym;
    SDLMod mod;
    Uint16 unicode;
} SDL_keysym;

enum {
    SDL_NOEVENT         = 0,
    SDL_KEYDOWN         = 2,
    SDL_KEYUP           = 3,
    SDL_MOUSEMOTION     = 4,
    SDL_MOUSEBUTTONDOWN = 5,
    SDL_MOUSEBUTTONUP   = 6,
    SDL_JOYAXISMOTION   = 7,
    SDL_JOYHATMOTION    = 9,
    SDL_JOYBUTTONDOWN   = 10,
    SDL_JOYBUTTONUP     = 11,
    SDL_QUIT            = 12,
};

typedef struct {
    Uint8      type, which, state;
    SDL_keysym keysym;
} SDL_KeyboardEvent;
typedef struct {
    Uint8  type, which, state;
    Uint16 x, y;
    Sint16 xrel, yrel;
} SDL_MouseMotionEvent;
typedef struct {
    Uint8  type, which, button, state;
    Uint16 x, y;
} SDL_MouseButtonEvent;
typedef struct {
    Uint8  type, which, axis;
    Sint16 value;
} SDL_JoyAxisEvent;
typedef struct {
    Uint8 type, which, hat, value;
} SDL_JoyHatEvent;
typedef struct {
    Uint8 type, which, button, state;
} SDL_JoyButtonEvent;

typedef union {
    Uint8                type;
    SDL_KeyboardEvent    key;
    SDL_MouseMotionEvent motion;
    SDL_MouseButtonEvent button;
    SDL_JoyAxisEvent     jaxis;
    SDL_JoyHatEvent      jhat;
    SDL_JoyButtonEvent   jbutton;
} SDL_Event;

#define SDL_HAT_CENTERED  0
#define SDL_HAT_UP        1
#define SDL_HAT_RIGHT     2
#define SDL_HAT_DOWN      4
#define SDL_HAT_LEFT      8
#define SDL_HAT_RIGHTUP   (SDL_HAT_RIGHT | SDL_HAT_UP)
#define SDL_HAT_RIGHTDOWN (SDL_HAT_RIGHT | SDL_HAT_DOWN)
#define SDL_HAT_LEFTUP    (SDL_HAT_LEFT | SDL_HAT_UP)
#define SDL_HAT_LEFTDOWN  (SDL_HAT_LEFT | SDL_HAT_DOWN)

#define SDL_BUTTON(x) (1 << ((x) - 1))
#define SDL_DISABLE   0
#define SDL_ENABLE    1

#define SDL_DEFAULT_REPEAT_DELAY    400
#define SDL_DEFAULT_REPEAT_INTERVAL 90

int         SDL_PollEvent(SDL_Event* event);
int         SDL_EnableKeyRepeat(int delay, int interval);
Uint8*      SDL_GetKeyState(int* numkeys);
SDLMod      SDL_GetModState(void);
const char* SDL_GetKeyName(int key);
Uint8       SDL_GetMouseState(int* x, int* y);
#define SDL_ShowCursor(toggle) ((void)(toggle))

Uint32 SDL_GetTicks(void);
void   SDL_Delay(Uint32 ms);

// Not SDL's: the pointer is there after the mouse moved, until a key.
bool sx_mouse_shown(void);

#ifdef __cplusplus
}
#endif
