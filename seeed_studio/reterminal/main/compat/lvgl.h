// seeed_studio/reterminal/main/compat/lvgl.h
// Purpose:
//   Stand-in for LVGL's header, so the shared Indicator sources that only use its icon names build without LVGL.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

// This firmware draws with ui/gfx.c, not LVGL, and its fonts have no icons, so
// every icon named by format/measurement.c and format/station_health.c is empty.
#define LV_SYMBOL_CHARGE ""
#define LV_SYMBOL_TINT ""
#define LV_SYMBOL_EYE_OPEN ""
#define LV_SYMBOL_WARNING ""
#define LV_SYMBOL_LIST ""
#define LV_SYMBOL_UP ""
#define LV_SYMBOL_REFRESH ""
#define LV_SYMBOL_BATTERY_1 ""
