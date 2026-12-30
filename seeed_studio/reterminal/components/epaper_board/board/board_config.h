// seeed_studio/reterminal/components/epaper_board/board/board_config.h
// Purpose:
//   What sets the reTerminal E1002 apart from the other e-paper displays.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

// Plain C with no ESP-IDF, so the host tests can use it. The pins are in board_pins.h.

// Whether the panel has colours, 0 or 1. Without them, some things are drawn differently.
#define BOARD_COLOUR 1
// Whether to offer Always On, 0 or 1: for a board that can't tell that a wall
// charger is connected, so the user has to say.
#define BOARD_HAS_ALWAYS_ON 0
// How this device introduces itself to web services; the National Weather Service requires it.
#define BOARD_USER_AGENT "SenseCAP_Weather-reTerminal/1.0 (self-hosted personal weather dashboard)"
// Third-party credits for the screen driver, for the About page: string literals, each followed by a comma.
#define BOARD_SCREEN_CREDITS \
    "Zephyr Project: screen driver (Apache-2.0)", \
    "Waveshare: screen settings (MIT)",

// Text that differs between boards. The longer ones are English keys for tr().

// The device's own setup network, before the end of its MAC address.
#define DEVICE_NETWORK_PREFIX "reTerminal-"
// Heading of the setup screen.
#define DEVICE_TEXT_SET_UP "Set Up reTerminal E1002"
// Under "No Connection".
#define DEVICE_TEXT_NO_CONNECTION \
    "Check your Wi-Fi network, then press the green button. To set up again, hold the green button for five seconds."
// Under "Battery Empty".
#define DEVICE_TEXT_CHARGE "Charge the device, then press the green button."
// On the About page, when the web settings page is off.
#define DEVICE_TEXT_WEB_OFF \
    "To change settings in a web browser, press the green button on this page. Wi-Fi then stays on for 10 minutes."
// Under the refresh intervals on the web settings page.
#define DEVICE_TEXT_REFRESH \
    "Each refresh flashes the screen for about 30 seconds. From 22:00 to 06:00 it refreshes at most once an hour."
