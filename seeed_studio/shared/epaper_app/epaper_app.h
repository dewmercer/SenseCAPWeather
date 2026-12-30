// seeed_studio/shared/epaper_app/epaper_app.h
// Purpose:
//   The weather display app for battery-powered e-paper devices.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include "board/board.h"

// Runs the app. Call from app_main(), which ESP-IDF calls at power-on and after
// every deep sleep. board: the device; must stay valid. Doesn't return.
_Noreturn void epaper_app_run(const board_t *board);
