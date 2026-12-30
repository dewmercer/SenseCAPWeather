// seeed_studio/indicator/main/storage/brightness_store.c
// Purpose:
//   NVS persistence of the Brightness and Night Dimming choices; see
//   storage/brightness_store.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "brightness_store.h"

#include "storage/nvs_util.h"

// This store's own NVS namespace (≤15 chars). Fixed string.
static const char *NVS_NAMESPACE = "sensecap_bright";

// NVS keys for the brightness and night-dimming choices (u8 each). Fixed.
static const char *KEY_LEVEL = "level";
static const char *KEY_NIGHT = "night";

// Backlight percentage for each brightness_level_t, indexed by its value.
static const int BRIGHTNESS_PERCENT[] = {25, 50, 75, 100};

// See brightness_store.h for this function's full contract.
esp_err_t brightness_store_init(void)
{
    return ESP_OK;
}

// See brightness_store.h for this function's full contract.
esp_err_t brightness_store_load(brightness_level_t *out_level, night_dim_t *out_night)
{
    const uint8_t level = nvs_util_load_u8(NVS_NAMESPACE, KEY_LEVEL, BRIGHTNESS_100);
    const uint8_t night = nvs_util_load_u8(NVS_NAMESPACE, KEY_NIGHT, NIGHT_DIM_OFF);
    *out_level = level <= BRIGHTNESS_100 ? (brightness_level_t)level : BRIGHTNESS_100;
    *out_night = night <= NIGHT_DIM_11PM_7AM ? (night_dim_t)night : NIGHT_DIM_OFF;
    return ESP_OK;
}

// See brightness_store.h for this function's full contract.
esp_err_t brightness_store_save_level(brightness_level_t level)
{
    return nvs_util_save_u8(NVS_NAMESPACE, KEY_LEVEL, (uint8_t)level);
}

// See brightness_store.h for this function's full contract.
esp_err_t brightness_store_save_night(night_dim_t night)
{
    return nvs_util_save_u8(NVS_NAMESPACE, KEY_NIGHT, (uint8_t)night);
}

// See brightness_store.h for this function's full contract.
int brightness_level_percent(brightness_level_t level)
{
    return (unsigned)level <= BRIGHTNESS_100 ? BRIGHTNESS_PERCENT[level] : 100;
}
