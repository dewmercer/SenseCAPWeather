// seeed_studio/xiao75/main/profile.c
// Purpose:
//   Implementation of profile.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "profile.h"

#include <stddef.h>

// Whose code board/epd_uc8179.c uses.
static const char *const SCREEN_CREDITS[] = {
    "Waveshare: screen driver (MIT)",
    NULL,
};

// See profile.h. Button 3 is this board's refresh button.
const board_profile_t XIAO75_PROFILE = {
    .width = 800,
    .height = 480,
    .inks = 2,
    .battery = true,
    .always_on_option = true, // it can see a computer on USB, but not a wall charger
    .user_agent = "SenseCAP_Weather-XIAO75/1.0 (self-hosted personal weather dashboard)",
    .network_name = "Weather-",
    .screen_credits = SCREEN_CREDITS,
    .set_up = "Set Up Weather Display",
    .no_connection =
        "Check your Wi-Fi network, then press button 3. To set up again, hold button 3 for five seconds.",
    .charge = "Charge the device, then press button 3.",
    .web_off =
        "To change settings in a web browser, press button 3 on this page. Wi-Fi then stays on for 10 minutes.",
    .refresh =
        "Each refresh flashes the screen for a few seconds. From 22:00 to 06:00 it refreshes at most once an hour.",
};
