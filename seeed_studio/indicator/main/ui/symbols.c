// seeed_studio/indicator/main/ui/symbols.c
// Purpose:
//   Implementation of ui/symbols.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "ui/symbols.h"

#include "format/measurement.h"
#include "lvgl.h"

// See symbols.h.
const char *symbol_for_measurement(const char *measurement_id)
{
    // Barometric pressure has no icon of its own: LV_SYMBOL_LIST, like anything unknown.
    switch (measurement_icon(measurement_id)) {
    case MEASUREMENT_ICON_TEMPERATURE: return LV_SYMBOL_CHARGE; // no thermometer; closest available
    case MEASUREMENT_ICON_WATER: return LV_SYMBOL_TINT;
    case MEASUREMENT_ICON_LIGHT: return LV_SYMBOL_EYE_OPEN;
    case MEASUREMENT_ICON_CAUTION: return LV_SYMBOL_WARNING;
    case MEASUREMENT_ICON_DIRECTION: return LV_SYMBOL_UP;
    case MEASUREMENT_ICON_WIND: return LV_SYMBOL_REFRESH;
    case MEASUREMENT_ICON_OTHER: break;
    }
    return LV_SYMBOL_LIST;
}
