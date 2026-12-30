// seeed_studio/indicator/main/storage/theme_store.c
// Purpose:
//   NVS persistence of the Light/Dark theme; see storage/theme_store.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "theme_store.h"

#include "storage/nvs_util.h"

// Own NVS namespace, separate from every other store's own (same
// physical "nvs" partition — see ../../partitions.csv). Fixed string,
// never changes at runtime.
static const char *NVS_NAMESPACE = "sensecap_theme";

// NVS key under NVS_NAMESPACE that stores the theme (an app_theme_t, as
// an int32). Fixed, never changes at runtime.
static const char *KEY_THEME = "theme";

// See theme_store.h for this function's full argument/return-value
// contract.
esp_err_t theme_store_init(void)
{
    // Nothing to do beyond nvs_util_init() (called once in app_main.c
    // for the whole app) — kept as its own function so callers don't need
    // to know that detail, and so a future migration/versioning step has
    // somewhere to live. Mirrors credentials_store_init()/
    // unit_preferences_store_init() exactly.
    return ESP_OK;
}

// See theme_store.h for this function's full argument/return-value
// contract.
esp_err_t theme_store_load(app_theme_t *out)
{
    *out = (app_theme_t)nvs_util_load_i32(NVS_NAMESPACE, KEY_THEME, APP_THEME_LIGHT);
    return ESP_OK;
}

// See theme_store.h for this function's full argument/return-value
// contract.
esp_err_t theme_store_save(app_theme_t theme)
{
    return nvs_util_save_i32(NVS_NAMESPACE, KEY_THEME, (int32_t)theme);
}
