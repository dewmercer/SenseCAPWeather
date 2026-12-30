// seeed_studio/indicator/main/ui/about_screen.h
// Purpose:
//   The About page: the version, licence and data sources, and where to change the
//   settings in a web browser.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

// Builds and shows the page, remembering the current screen to return to.
// Must be called from the LVGL task. Takes no arguments. Returns: nothing (void).
void about_screen_show(void);
