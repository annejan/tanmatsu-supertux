// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The port's own screens, before and after the game: a text in an 8x16 font,
// doubled, in a picture of SXP_MAX_W x SXP_MAX_H.

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// `message` is broken into lines. `footer` may be NULL.
void sx_text_screen(uint16_t* picture, const char* message, const char* footer);

#ifdef __cplusplus
}
#endif
