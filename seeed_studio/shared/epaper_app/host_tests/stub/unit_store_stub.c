// seeed_studio/shared/epaper_app/host_tests/stub/unit_store_stub.c
// Purpose:
//   Host stand-in for storage/unit_preferences_store.c: keeps the units in memory instead of flash.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#include "storage/unit_preferences_store.h"

// The saved units. Starts at the firmware's defaults.
static unit_preferences_t s_saved = {UNIT_TEMPERATURE_FAHRENHEIT, UNIT_PRESSURE_INHG, UNIT_SPEED_KNOTS, UNIT_RAIN_MM};

// Takes no arguments. Returns: ESP_OK.
esp_err_t unit_preferences_store_init(void) { return ESP_OK; }
// out: receives the saved units. Returns: ESP_OK.
esp_err_t unit_preferences_store_load(unit_preferences_t *out) { *out = s_saved; return ESP_OK; }
// prefs: units to keep. Returns: ESP_OK.
esp_err_t unit_preferences_store_save(const unit_preferences_t *prefs) { s_saved = *prefs; return ESP_OK; }
