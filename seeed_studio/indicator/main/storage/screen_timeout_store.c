// seeed_studio/indicator/main/storage/screen_timeout_store.c
// Purpose:
//   NVS persistence of the screen timeout; see storage/screen_timeout_store.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "screen_timeout_store.h"

#include "storage/nvs_util.h"

// Own NVS namespace, separate from every other store's own (same
// physical "nvs" partition — see ../../partitions.csv). Fixed string,
// never changes at runtime.
static const char *NVS_NAMESPACE = "sensecap_idle";

// NVS key under NVS_NAMESPACE that stores the timeout (a
// screen_timeout_t, as an int32). Fixed, never changes at runtime.
static const char *KEY_TIMEOUT = "timeout";

// See screen_timeout_store.h for this function's full argument/
// return-value contract.
esp_err_t screen_timeout_store_init(void)
{
    // Nothing to do beyond nvs_util_init() (called once in app_main.c
    // for the whole app) — kept as its own function so callers don't need
    // to know that detail, and so a future migration/versioning step has
    // somewhere to live. Mirrors theme_store_init() exactly.
    return ESP_OK;
}

// See screen_timeout_store.h for this function's full argument/
// return-value contract.
esp_err_t screen_timeout_store_load(screen_timeout_t *out)
{
    *out = (screen_timeout_t)nvs_util_load_i32(NVS_NAMESPACE, KEY_TIMEOUT, SCREEN_TIMEOUT_10S);
    return ESP_OK;
}

// See screen_timeout_store.h for this function's full argument/
// return-value contract.
esp_err_t screen_timeout_store_save(screen_timeout_t timeout)
{
    return nvs_util_save_i32(NVS_NAMESPACE, KEY_TIMEOUT, (int32_t)timeout);
}
