// seeed_studio/shared/epaper_app/setup.h
// Purpose:
//   Setting the device up: over its own Wi-Fi network, or from the phone app.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>

#include "board/board.h"

// Offers setup until it's complete, then restarts with clean memory: from a
// browser on the device's own network, or by pairing with the phone app.
// On battery it gives up after a while and sleeps until a button is pressed.
// board: the device. can_cancel: a button press goes back to the pages, because
// the device is already set up. show: puts what has been drawn on the panel.
// Doesn't return.
_Noreturn void setup_run(const board_t *board, bool can_cancel, void (*show)(void));
