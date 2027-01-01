// seeed_studio/xiao29/main/profile.c
// Purpose:
//   Implementation of profile.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "profile.h"

#include <stddef.h>

// Whose code board/epd_jd79661.c uses.
static const char *const SCREEN_CREDITS[] = {
    "Adafruit_EPD: screen driver (MIT)",
    NULL,
};

// See profile.h.
const board_profile_t XIAO29_PROFILE = {
    .width = 296,
    .height = 128,
    .inks = 4,
    .battery = false, // nothing measures one, so it's treated as always plugged in
    .always_on_option = false,
    .user_agent = "SenseCAP_Weather-XIAO29/1.0 (self-hosted personal weather dashboard)",
    .network_name = "Weather-",
    .screen_credits = SCREEN_CREDITS,
    .set_up = "Set Up Weather Display",
    .no_connection = "Check your Wi-Fi network. To set up again, hold the BOOT button for five seconds.",
    .charge = NULL,
    .web_off = NULL,
    .refresh =
        "Each refresh flashes the screen for about 30 seconds. From 22:00 to 06:00 it refreshes at most once an hour.",
};
