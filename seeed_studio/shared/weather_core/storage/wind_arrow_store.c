// seeed_studio/shared/weather_core/storage/wind_arrow_store.c
// Purpose:
//   NVS persistence for the Wind Arrows choice; see storage/wind_arrow_store.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "storage/wind_arrow_store.h"

#include <stdbool.h>

#include "storage/nvs_util.h"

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
        const int32_t value = nvs_util_get_i32(NVS_NAMESPACE, KEY_CONVENTION, WIND_ARROWS_FROM);
        s_convention = value == WIND_ARROWS_TO ? WIND_ARROWS_TO : WIND_ARROWS_FROM;
    }
    return s_convention;
}

// See wind_arrow_store.h.
esp_err_t wind_arrow_store_set(wind_arrow_convention_t convention)
{
    s_convention = convention;
    s_loaded = true;
    return nvs_util_set_i32(NVS_NAMESPACE, KEY_CONVENTION, (int32_t)convention);
}
