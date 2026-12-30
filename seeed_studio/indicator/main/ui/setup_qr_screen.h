// seeed_studio/indicator/main/ui/setup_qr_screen.h
// Purpose:
//   The setup screen with two QR codes: one joins the device's own Wi-Fi network, the
//   other opens the setup page on it.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include "net/web_setup.h"

// Builds and shows the screen. info: what to show; copied. address: the
// device's on its own network. on_back: called when Back is tapped; must not be
// NULL. Returns: nothing (void). Call from the LVGL task, or with display_lvgl_lock() held.
void setup_qr_screen_show(const web_setup_info_t *info, const char *address, void (*on_back)(void));
