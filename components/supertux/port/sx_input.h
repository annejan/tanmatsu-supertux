// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The badge's keyboard, and a USB keyboard, gamepad and mouse.

#pragma once

#include <stdbool.h>

#include "sx_platform.h"

void sx_input_start(void);
void sx_input_stop(void);
bool sx_input_poll(sxp_event_t* ev);
