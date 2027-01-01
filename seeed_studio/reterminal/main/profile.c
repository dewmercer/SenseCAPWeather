// seeed_studio/reterminal/main/profile.c
// Purpose:
//   Implementation of profile.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "profile.h"

#include <stddef.h>

// Whose code board/epd_ed2208.c uses.
static const char *const SCREEN_CREDITS[] = {
    "Zephyr Project: screen driver (Apache-2.0)",
    "Waveshare: screen settings (MIT)",
    NULL,
};

// See profile.h.
const board_profile_t RETERMINAL_PROFILE = {
    .width = 800,
    .height = 480,
    .inks = 6,
    .battery = true,
    .always_on_option = false, // its charger chip can tell
    .user_agent = "SenseCAP_Weather-reTerminal/1.0 (self-hosted personal weather dashboard)",
    .network_name = "reTerminal-",
    .screen_credits = SCREEN_CREDITS,
    .set_up = "Set Up reTerminal E1002",
    .no_connection =
        "Check your Wi-Fi network, then press the green button. To set up again, hold the green button for five seconds.",
    .charge = "Charge the device, then press the green button.",
    .web_off =
        "To change settings in a web browser, press the green button on this page. Wi-Fi then stays on for 10 minutes.",
    .refresh =
        "Each refresh flashes the screen for about 30 seconds. From 22:00 to 06:00 it refreshes at most once an hour.",
};
