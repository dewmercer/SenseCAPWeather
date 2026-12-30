// seeed_studio/shared/weather_core/storage/wind_arrow_store.h
// Purpose:
//   Persists the user's Wind Arrows choice (which way the Wind Direction chart's arrows
//   point) in NVS, with a RAM copy so the chart can read it without touching flash.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include "esp_err.h"
#include "format/wind_arrows.h"

// The saved choice, or WIND_ARROWS_FROM (the default) if nothing has been saved or NVS can't
// be read. Loads from NVS on first call, then answers from RAM. Call from the LVGL task.
// Returns: the current choice.
wind_arrow_convention_t wind_arrow_store_get(void);

// Saves a choice (RAM copy first, so the UI reflects it even if the write fails).
// convention: the choice to keep.
// Returns: ESP_OK, or the NVS error that stopped the write.
esp_err_t wind_arrow_store_set(wind_arrow_convention_t convention);
