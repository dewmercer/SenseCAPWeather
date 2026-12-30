// seeed_studio/shared/epaper_app/ui/weather_icon.h
// Purpose:
//   Weather condition icons drawn in the panel's inks.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include "format/forecast.h"

// Draws a condition icon, about 48 x 44 pixels.
// cx, cy: its centre. icon: a forecast_icon_t. Returns: nothing (void).
void weather_icon_draw(int cx, int cy, forecast_icon_t icon);
