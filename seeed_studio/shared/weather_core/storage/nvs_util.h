// seeed_studio/shared/weather_core/storage/nvs_util.h
// Purpose:
//   Reads and saves single settings in flash (NVS), for the stores beside it.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

// Each store has its own namespace. Namespaces and keys are at most 15
// characters. Changing one, or the type saved under it, loses what devices in
// use have saved. Safe from any task.

// Opens flash storage. Storage that can't be read is erased, so the device has
// to be set up again. Call once at start-up, before anything below.
// Takes no arguments. Returns: ESP_OK or the NVS error.
esp_err_t nvs_util_init(void);

// Reads a string. space, key: where it is. out/size: receives it, or "" if there
// is none or it doesn't fit; size > 0. Returns: ESP_OK or the NVS error.
esp_err_t nvs_util_get_str(const char *space, const char *key, char *out, size_t size);

// Saves a string. space, key: where. value: the string, or NULL to remove it.
// Returns: ESP_OK or the NVS error, which is logged.
esp_err_t nvs_util_set_str(const char *space, const char *key, const char *value);

// Reads a number saved with nvs_util_set_i32(). space, key: where it is.
// fallback: what to return if there is none. Returns: the number.
int32_t nvs_util_get_i32(const char *space, const char *key, int32_t fallback);

// Saves a number. space, key: where. value: any.
// Returns: ESP_OK or the NVS error, which is logged.
esp_err_t nvs_util_set_i32(const char *space, const char *key, int32_t value);

// The same for a number saved in one byte, a type of its own in NVS.
uint8_t nvs_util_get_u8(const char *space, const char *key, uint8_t fallback);
esp_err_t nvs_util_set_u8(const char *space, const char *key, uint8_t value);
