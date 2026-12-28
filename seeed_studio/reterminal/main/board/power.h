// seeed_studio/reterminal/main/board/power.h
// Purpose:
//   Battery level, USB detection and deep sleep.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>

// Switches off the parts this firmware doesn't use, or uses only now and then.
// Call once at boot. Takes no arguments. Returns: nothing (void).
void power_init(void);

// Measures the battery; blocks for about 10 ms. Takes no arguments.
// Returns: 0-100 %, or -1 if it can't be read. Reads high while charging.
int power_battery_percent(void);

// Whether to behave as on USB power: it's connected, or power_set_always_on()
// said to. Takes no arguments. Returns: true if so.
bool power_on_usb(void);

// Whether power is known to be connected. The reTerminal asks its charger chip.
// The black-and-white kit can only see a computer, not a wall charger.
// Takes no arguments. Returns: true if it is; false on battery or if unknown.
bool power_supplied(void);

// Sets whether to behave as on USB power whatever is connected, which only the
// black-and-white kit allows. on: true to. Returns: nothing (void).
void power_set_always_on(bool on);

// Sleeps until a button is pressed or the time is up, then restarts through
// app_main(). A button still held down after a few seconds can't wake it.
// seconds: time to sleep; 0 or less to wait for a button only.
// Doesn't return.
_Noreturn void power_sleep(long seconds);
