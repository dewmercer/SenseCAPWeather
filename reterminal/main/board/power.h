// reterminal/main/board/power.h
// Purpose:
//   Battery level, USB detection and deep sleep.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>

// Switches off the SD card and microphone, which this firmware doesn't use.
// Call once at boot. Takes no arguments. Returns: nothing (void).
void power_init(void);

// Measures the battery; blocks for about 10 ms. Takes no arguments.
// Returns: 0-100 %, or -1 if it can't be read. Reads high while charging.
int power_battery_percent(void);

// Whether USB power is connected, as the charger chip reports it. Takes no arguments.
// Returns: true on USB; false on battery or if the charger doesn't answer.
bool power_on_usb(void);

// Sleeps until a button is pressed or the time is up, then restarts through
// app_main(). A button still held down after a few seconds can't wake it.
// seconds: time to sleep; 0 or less to wait for a button only.
// Doesn't return.
_Noreturn void power_sleep(long seconds);
