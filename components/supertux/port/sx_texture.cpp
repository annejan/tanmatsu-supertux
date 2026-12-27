// SPDX-FileCopyrightText: 2000-2004 Bill Kendrick, Tobias Glaesser, Ingo Ruhnke and the SuperTux team
// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// In the place of the engine's texture.cpp: its Surface class on top of
// sx_image.c and sx_draw.c.

#include "texture.h"

#include <math.h>

#include "globals.h"
#include "setup.h"
#include "sx_engine.h"
#include "sx_image.h"

Surface::Surfaces Surface::surfaces;

SurfaceData::SurfaceData(SDL_Surface* surf, int use_alpha_)
    : type(SURFACE), surface(surf), use_alpha(use_alpha_), x(0), y(0), w(0), h(0) {
}

SurfaceData::SurfaceData(const std::string& file_, int use_alpha_)
    : type(LOAD), surface(0), file(file_), use_alpha(use_alpha_), x(0), y(0), w(0), h(0) {
}

SurfaceData::SurfaceData(const std::string& file_, int x_, int y_, int w_, int h_, int use_alpha_)
    : type(LOAD_PART), surface(0), file(file_), use_alpha(use_alpha_), x(x_), y(y_), w(w_), h(h_) {
}

SurfaceData::~SurfaceData() {
}

// The sprite of a surface, with the size it has. `use_alpha` of the engine:
// IGNORE_ALPHA is a background; SX_SHADOW_ALPHA is the shadow of a font.
class SpriteImpl : public SurfaceImpl {
   public:
    const sx_sprite_t* sprite;
    const sx_sprite_t* large;  // as large as the screen
    int                large_w;
    bool               shared;
    std::string        file;

    explicit SpriteImpl(const SurfaceData& data) : large(0), large_w(0), shared(true), file(data.file) {
        const int how = data.use_alpha == IGNORE_ALPHA ? SX_SOLID : (data.use_alpha == SX_SHADOW_ALPHA ? SX_SHADOW : 0);
        sprite        = sx_image_get(file.c_str(), data.x, data.y, data.w, data.h, how);
        if (sprite == 0) {
            st_abort("Can't load", file);
        }
        w = sx_sprite_w(sprite);
        h = sx_sprite_h(sprite);
    }

    explicit SpriteImpl(const sx_sprite_t* own) : sprite(own), large(0), large_w(0), shared(false) {
        w = sprite != 0 ? sx_sprite_w(sprite) : 0;
        h = sprite != 0 ? sx_sprite_h(sprite) : 0;
    }

    ~SpriteImpl() {
        if (shared) {
            sx_image_put(sprite);
            sx_image_put(large);
        } else {
            sx_sprite_free(const_cast<sx_sprite_t*>(sprite));
        }
    }

    // Down to a whole pixel, also left of the screen's edge, so that tiles
    // stay next to each other.
    int draw(float x, float y, Uint8 alpha, bool) {
        sx_draw_sprite(sprite, 0, 0, (int)floorf(x), (int)floorf(y), w, h, alpha);
        return 0;
    }

    int draw_part(float sx, float sy, float x, float y, float pw, float ph, Uint8 alpha, bool) {
        sx_draw_sprite(sprite, (int)sx, (int)sy, (int)floorf(x), (int)floorf(y), (int)pw, (int)ph, alpha);
        return 0;
    }

    int draw_bg(Uint8 alpha, bool) {
        if (shared && (w != screen->w || h != screen->h)) {
            if (large == 0 || large_w != screen->w) {
                sx_image_put(large);
                large   = sx_image_cover(file.c_str(), screen->w, screen->h);
                large_w = screen->w;
            }
            sx_draw_sprite(large, 0, 0, 0, 0, screen->w, screen->h, alpha);
            return 0;
        }
        return draw(0, 0, alpha, false);
    }

    // Only the level editor stretches.
    int draw_stretched(float x, float y, int, int, Uint8 alpha, bool update) {
        return draw(x, y, alpha, update);
    }
};

SurfaceImpl::SurfaceImpl() : sdl_surface(0), w(0), h(0) {
}

SurfaceImpl::~SurfaceImpl() {
}

static void set(Surface* s, SurfaceImpl* impl) {
    s->impl = impl;
    s->w    = impl->w;
    s->h    = impl->h;
}

Surface::Surface(const std::string& file, int use_alpha) : data(file, use_alpha) {
    set(this, new SpriteImpl(data));
}

Surface::Surface(const std::string& file, int x, int y, int w_, int h_, int use_alpha)
    : data(file, x, y, w_, h_, use_alpha) {
    set(this, new SpriteImpl(data));
}

// Only for CaptureScreen(): there are no SDL surfaces here.
Surface::Surface(SDL_Surface* surf, int use_alpha) : data(surf, use_alpha) {
    set(this, new SpriteImpl(sx_draw_capture()));
}

Surface::~Surface() {
    delete impl;
}

Surface* Surface::CaptureScreen() {
    return new Surface(screen, IGNORE_ALPHA);
}

void Surface::reload() {
}

void Surface::reload_all() {
}

void Surface::debug_check() {
}

void Surface::draw(float x, float y, Uint8 alpha, bool update) {
    impl->draw(x, y, alpha, update);
}

void Surface::draw_bg(Uint8 alpha, bool update) {
    impl->draw_bg(alpha, update);
}

void Surface::draw_part(float sx, float sy, float x, float y, float pw, float ph, Uint8 alpha, bool update) {
    impl->draw_part(sx, sy, x, y, pw, ph, alpha, update);
}

void Surface::draw_stretched(float x, float y, int w_, int h_, Uint8 alpha, bool update) {
    impl->draw_stretched(x, y, w_, h_, alpha, update);
}

void sx_draw_background(Surface* s, int from) {
    // The backgrounds are 640 wide and go round.
    from %= s->w;
    if (from < 0) {
        from += s->w;
    }
    for (int x = -from; x < screen->w; x += s->w) {
        s->draw(x, 0);
    }
}
