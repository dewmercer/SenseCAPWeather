// seeed_studio/indicator/main/storage/wind_arrow_store.c
// Purpose:
//   NVS persistence for the Wind Arrows choice; see storage/wind_arrow_store.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "wind_arrow_store.h"

#include <stdbool.h>

#include "esp_log.h"
#include "nvs.h"

// ESP_LOG tag for every log line this file emits. Fixed string.
static const char *TAG = "wind_arrow_store";

// Own NVS namespace, separate from every other store's (same "nvs" partition). Fixed string,
// at most 15 characters: nvs_open() refuses a longer one.
static const char *NVS_NAMESPACE = "sensecap_wind";

// NVS key under NVS_NAMESPACE holding the choice (a wind_arrow_convention_t, as an int32). Fixed.
static const char *KEY_CONVENTION = "convention";

// The RAM copy of the choice; valid once s_loaded is true. Values: 0 (FROM) or 1 (TO).
static wind_arrow_convention_t s_convention = WIND_ARROWS_FROM;
// Whether s_convention has been read from NVS (or set) yet.
static bool s_loaded = false;

// See wind_arrow_store.h.
wind_arrow_convention_t wind_arrow_store_get(void)
{
    if (!s_loaded) {
        s_loaded = true;
        nvs_handle_t handle;
        if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle) == ESP_OK) {
            int32_t value = WIND_ARROWS_FROM;
            nvs_get_i32(handle, KEY_CONVENTION, &value); // stays FROM on any failure
            s_convention = value == WIND_ARROWS_TO ? WIND_ARROWS_TO : WIND_ARROWS_FROM;
            nvs_close(handle);
        }
    }
    return s_convention;
}

// See wind_arrow_store.h.
esp_err_t wind_arrow_store_set(wind_arrow_convention_t convention)
{
    s_convention = convention;
    s_loaded = true;
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_open (readwrite) failed: %s", esp_err_to_name(err));
        return err;
    }
    err = nvs_set_i32(handle, KEY_CONVENTION, (int32_t)convention);
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "wind_arrow_store_set failed: %s", esp_err_to_name(err));
    }
    return err;
}
