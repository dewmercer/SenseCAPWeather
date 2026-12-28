// seeed_studio/reterminal/main/model/device_text.h
// Purpose:
//   The text that differs between the reTerminal E1002 and the black-and-white
//   7.5" kit (seeed_studio/xiao75/, built with BOARD_XIAO75). The longer ones are English
//   keys for tr().
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#if BOARD_XIAO75
// The device's own setup network, before the end of its MAC address.
#define DEVICE_NETWORK_PREFIX "Weather-"
// Heading of the setup screen.
#define DEVICE_TEXT_SET_UP "Set Up Weather Display"
// Under "No Connection". Button 3 is this board's refresh button.
#define DEVICE_TEXT_NO_CONNECTION \
    "Check your Wi-Fi network, then press button 3. To set up again, hold button 3 for five seconds."
// Under "Battery Empty".
#define DEVICE_TEXT_CHARGE "Charge the device, then press button 3."
// On the About page, when the web settings page is off.
#define DEVICE_TEXT_WEB_OFF \
    "To change settings in a web browser, press button 3 on this page. Wi-Fi then stays on for 10 minutes."
// Under the refresh intervals on the web settings page.
#define DEVICE_TEXT_REFRESH \
    "Each refresh flashes the screen for a few seconds. From 22:00 to 06:00 it refreshes at most once an hour."
#else
// As above, for the reTerminal E1002, whose refresh button is green.
#define DEVICE_NETWORK_PREFIX "reTerminal-"
#define DEVICE_TEXT_SET_UP "Set Up reTerminal E1002"
#define DEVICE_TEXT_NO_CONNECTION \
    "Check your Wi-Fi network, then press the green button. To set up again, hold the green button for five seconds."
#define DEVICE_TEXT_CHARGE "Charge the device, then press the green button."
#define DEVICE_TEXT_WEB_OFF \
    "To change settings in a web browser, press the green button on this page. Wi-Fi then stays on for 10 minutes."
#define DEVICE_TEXT_REFRESH \
    "Each refresh flashes the screen for about 30 seconds. From 22:00 to 06:00 it refreshes at most once an hour."
#endif
