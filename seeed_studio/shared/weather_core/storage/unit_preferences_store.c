// seeed_studio/shared/weather_core/storage/unit_preferences_store.c
// Purpose:
//   NVS persistence of the display-unit choices; see storage/unit_preferences_store.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "unit_preferences_store.h"

#include "storage/nvs_util.h"

// Own NVS namespace, separate from credentials_store.c's own (and from
// the Wi-Fi provisioning manager's) — same physical "nvs" partition (see
// ../../partitions.csv). Fixed string, never changes at runtime.
static const char *NVS_NAMESPACE = "sensecap_units";

// NVS key under NVS_NAMESPACE that stores the temperature field (an
// unit_temperature_t, as an int32). Fixed, never changes at runtime.
static const char *KEY_TEMPERATURE = "temperature";
// NVS key under NVS_NAMESPACE that stores the pressure field (an
// unit_pressure_t, as an int32). Fixed, never changes at runtime.
static const char *KEY_PRESSURE = "pressure";
// NVS key under NVS_NAMESPACE that stores the speed field (an
// unit_speed_t, as an int32). Fixed, never changes at runtime.
static const char *KEY_SPEED = "speed";
// NVS key under NVS_NAMESPACE that stores the rain field (a unit_rain_t, as
// an int32). Fixed, never changes at runtime.
static const char *KEY_RAIN = "rain";

// This app's default display units — matches
// UnitPreferenceKeys.defaultTemperature/defaultPressure/defaultSpeed in
// ios/SenseCAP_Weather/Formatting/UnitPreferences.swift exactly, so a
// freshly-flashed device (or one where NVS was erased) looks the same as
// this app's original single-unit behavior (before this feature
// existed). Fixed; only ever read, never modified.
static const unit_preferences_t kDefaultPreferences = {
    .temperature = UNIT_TEMPERATURE_FAHRENHEIT,
    .pressure = UNIT_PRESSURE_INHG,
    .speed = UNIT_SPEED_KNOTS,
    .rain = UNIT_RAIN_MM,
};

// See unit_preferences_store.h for this function's full argument/
// return-value contract.
esp_err_t unit_preferences_store_init(void)
{
    // Nothing to do beyond nvs_util_init() (called once in app_main.c
    // for the whole app) — kept as its own function so callers don't need
    // to know that detail, and so a future migration/versioning step has
    // somewhere to live. Mirrors credentials_store_init() exactly.
    return ESP_OK;
}

// See unit_preferences_store.h for this function's full argument/
// return-value contract.
esp_err_t unit_preferences_store_load(unit_preferences_t *out)
{
    const unit_preferences_t *d = &kDefaultPreferences;
    out->temperature = (unit_temperature_t)nvs_util_load_i32(NVS_NAMESPACE, KEY_TEMPERATURE, d->temperature);
    out->pressure = (unit_pressure_t)nvs_util_load_i32(NVS_NAMESPACE, KEY_PRESSURE, d->pressure);
    out->speed = (unit_speed_t)nvs_util_load_i32(NVS_NAMESPACE, KEY_SPEED, d->speed);
    out->rain = (unit_rain_t)nvs_util_load_i32(NVS_NAMESPACE, KEY_RAIN, d->rain);
    return ESP_OK;
}

// See unit_preferences_store.h for this function's full argument/
// return-value contract.
esp_err_t unit_preferences_store_save(const unit_preferences_t *prefs)
{
    esp_err_t err = nvs_util_save_i32(NVS_NAMESPACE, KEY_TEMPERATURE, (int32_t)prefs->temperature);
    if (err == ESP_OK) err = nvs_util_save_i32(NVS_NAMESPACE, KEY_PRESSURE, (int32_t)prefs->pressure);
    if (err == ESP_OK) err = nvs_util_save_i32(NVS_NAMESPACE, KEY_SPEED, (int32_t)prefs->speed);
    if (err == ESP_OK) err = nvs_util_save_i32(NVS_NAMESPACE, KEY_RAIN, (int32_t)prefs->rain);
    return err;
}
