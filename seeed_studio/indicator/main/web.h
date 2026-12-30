// seeed_studio/indicator/main/web.h
// Purpose:
//   The Indicator's web settings page, and what it does about changes made there.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

// Prepares the web pages, for setup and for settings. Call once, before setup
// or the dashboard starts. Takes no arguments. Returns: nothing (void).
void web_init(void);

// Serves the settings page from now on, whenever the device is connected, and
// carries out what's changed on it. Call once, after the dashboard and
// ui/idle_screen.h exist. Takes no arguments. Returns: nothing (void); without
// the memory for it, there's just no page.
void web_start(void);
