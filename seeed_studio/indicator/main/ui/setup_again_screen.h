// seeed_studio/indicator/main/ui/setup_again_screen.h
// Purpose:
//   Interface to the page that erases the device's Wi-Fi and SenseCAP details and starts setup again.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

// Settings -> Set Up Again: the way back into setup for a device whose Wi-Fi
// password, network or station has changed. Explains what will be erased, and
// does nothing until the user confirms. Back returns to the previous screen.

// Builds and shows the page, remembering the current screen to return to.
// Must be called from the LVGL task. Takes no arguments. Returns: nothing (void).
void setup_again_screen_show(void);
