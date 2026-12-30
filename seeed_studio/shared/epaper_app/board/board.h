// seeed_studio/shared/epaper_app/board/board.h
// Purpose:
//   What each e-paper display's own code provides, besides its screen (board/epd.h).
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>

// Each display's project has a component called epaper_board with these
// functions, epd_show(), board/board_config.h and board/board_pins.h.
// board_pins.h names the pins this library uses itself: PIN_BUTTON_LEFT,
// PIN_BUTTON_RIGHT, PIN_BUTTON_GREEN, PIN_LED and PIN_BATTERY_ENABLE.

// Switches off the parts the firmware doesn't use, and gets the rest ready.
// Called once at every start, before anything else here.
// Takes no arguments. Returns: nothing (void); aborts on failure.
void board_init(void);

// Whether power is known to be connected. Takes no arguments.
// Returns: true if it is; false on battery or if the board can't tell.
bool board_supplied(void);

// Measures the temperature and humidity around the display, if the board has a
// sensor. Blocks for up to about 20 ms. Called before Wi-Fi starts, which warms the board.
// celsius, humidity: receive °C and 0-100 %; must not be NULL.
// Returns: false, leaving both alone, if there's no sensor or no good reading.
bool board_read_indoor(float *celsius, float *humidity);
