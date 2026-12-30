// seeed_studio/indicator/main/setup.h
// Purpose:
//   Setting the device up, by pairing with a phone or by typing on the screen.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

// Shows the setup screen (ui/provisioning_choice_screen.h), whose two buttons
// are "Pair with Phone" (net/provisioning.h) and "Enter Manually"
// (ui/manual_entry_screen.h), and does the work behind both. Pairing leads
// straight to the dashboard; details typed in are tried out, saved if they work,
// and followed by a restart. Call once, after wifi_init(). Doesn't wait.
// Takes no arguments. Returns: nothing (void).
void setup_start(void);
