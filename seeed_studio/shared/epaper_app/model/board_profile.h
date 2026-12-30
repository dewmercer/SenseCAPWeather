// seeed_studio/shared/epaper_app/model/board_profile.h
// Purpose:
//   What a user can tell apart about the devices this app runs on. Only data, so
//   the host tests draw the pages for each of them.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>

// One device. Texts marked (tr) are English keys for tr(), so each needs its
// translations in format/i18n_strings.c and format/i18n_strings_zh.c.
typedef struct {
    bool colour;              // the panel has six inks; false for black and white
    bool always_on_option;    // offer "Always On", as the device can't tell when a wall charger is connected
    const char *user_agent;   // how it introduces itself to weather services; the National Weather Service requires it
    const char *network_name; // start of its own setup network's name, before 6 digits; at most 25 characters
    const char *const *screen_credits; // whose code the screen's driver uses, for the About page: up to two lines, then NULL
    const char *set_up;        // (tr) heading of the setup screen
    const char *no_connection; // (tr) under "No Connection"
    const char *charge;        // (tr) under "Battery Empty"
    const char *web_off;       // (tr) on the About page, when the web settings page is off
    const char *refresh;       // (tr) under the refresh intervals on the web settings page
} board_profile_t;
