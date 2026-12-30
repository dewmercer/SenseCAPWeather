// seeed_studio/shared/epaper_app/epaper_app.h
// Purpose:
//   Entry point of the application that the e-paper displays share.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

// Runs the whole application: setup, updates, buttons, the web settings page
// and deep sleep. Call it from app_main(), which ESP-IDF calls at power-on and
// after every deep sleep. The board comes from the project's epaper_board
// component (board/board.h). Takes no arguments. Doesn't return.
void epaper_app_run(void);
