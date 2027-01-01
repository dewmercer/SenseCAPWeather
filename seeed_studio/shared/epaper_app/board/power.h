// seeed_studio/shared/epaper_app/board/power.h
// Purpose:
//   Battery level, USB detection and deep sleep.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>

#include "board/board.h"

// Gets ready to measure the battery. Call once at boot, before anything else
// here. board: the device; must stay valid. Returns: nothing (void).
void power_init(const board_t *board);

// Measures the battery; blocks for about 10 ms. Takes no arguments.
// Returns: 0-100 %, or -1 if it can't be read or the device can't measure it. Reads high while charging.
int power_battery_percent(void);

// Whether to behave as on USB power: it's connected, or power_set_always_on()
// said to. Takes no arguments. Returns: true if so.
bool power_on_usb(void);

// Whether power is known to be connected (board_t's supplied()).
// Takes no arguments. Returns: true if it is; false on battery or if unknown.
bool power_supplied(void);

// Whether power_set_always_on() said to behave as on USB power.
// Takes no arguments. Returns: true if so; always false without the profile's always_on_option.
bool power_always_on(void);

// Sets whether to behave as on USB power whatever is connected. Ignored
// without the profile's always_on_option. on: true to. Returns: nothing (void).
void power_set_always_on(bool on);

// Sleeps until a button is pressed or the time is up, then restarts through
// epaper_app_run(). A button still held down after a few seconds can't wake it.
// seconds: time to sleep; 0 or less to wait for a button only.
// Doesn't return.
_Noreturn void power_sleep(long seconds);
