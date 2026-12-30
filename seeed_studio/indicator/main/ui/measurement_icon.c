// seeed_studio/indicator/main/ui/measurement_icon.c
// Purpose:
//   Implementation of ui/measurement_icon.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "ui/measurement_icon.h"

#include <string.h>

#include "lvgl.h"

// See measurement_icon.h for this function's full contract.
const char *measurement_icon(const char *measurement_id)
{
    // Best-effort mapping onto LVGL's built-in symbol set (much smaller
    // than SF Symbols) — a close-enough visual match per tile, not a
    // literal translation of Measurement.swift's systemImage choices.
    if (strcmp(measurement_id, "4097") == 0 || strcmp(measurement_id, "4102") == 0 ||
        strcmp(measurement_id, "4124") == 0 || strcmp(measurement_id, "4202") == 0 ||
        strcmp(measurement_id, "4203") == 0) {
        return LV_SYMBOL_CHARGE; // no built-in thermometer glyph; closest available
    }
    if (strcmp(measurement_id, "4098") == 0 || strcmp(measurement_id, "4103") == 0) {
        return LV_SYMBOL_TINT;
    }
    if (strcmp(measurement_id, "4099") == 0) {
        return LV_SYMBOL_EYE_OPEN;
    }
    if (strcmp(measurement_id, "4100") == 0) {
        return LV_SYMBOL_WARNING;
    }
    if (strcmp(measurement_id, "4101") == 0) {
        return LV_SYMBOL_LIST;
    }
    if (strcmp(measurement_id, "4104") == 0) {
        return LV_SYMBOL_UP;
    }
    if (strcmp(measurement_id, "4105") == 0 || strcmp(measurement_id, "4191") == 0) {
        return LV_SYMBOL_REFRESH;
    }
    if (strcmp(measurement_id, "4113") == 0 || strcmp(measurement_id, "4213") == 0) {
        return LV_SYMBOL_TINT;
    }
    if (strcmp(measurement_id, "4190") == 0) {
        return LV_SYMBOL_WARNING;
    }
    return LV_SYMBOL_LIST;
}
