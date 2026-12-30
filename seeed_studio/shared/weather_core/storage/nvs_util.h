// seeed_studio/shared/weather_core/storage/nvs_util.h
// Purpose:
//   Saves and loads single settings in flash (NVS), for the stores in this directory and the firmwares' own.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

// In all of these, name is the store's NVS namespace and key the setting's
// key: 1-15 characters each. NVS remembers a setting's type, so always use the
// same type for the same key.

// Opens the settings. Call once at boot, before anything else here. Erases them
// if they're unreadable, as after a different firmware; the device then has to
// be set up again. Takes no arguments. Returns: nothing (void); aborts if the
// flash can't be used at all.
void nvs_util_init(void);

// Reads a text. out: receives it, or "" if there's none or it doesn't fit.
// size: room in out, bytes, at least 1. Returns: true if there was one.
bool nvs_util_load_text(const char *name, const char *key, char *out, size_t size);

// Saves a text. value: up to 3999 bytes, or NULL to remove what's saved.
// Returns: ESP_OK, or the NVS error, which is logged.
esp_err_t nvs_util_save_text(const char *name, const char *key, const char *value);

// Reads a whole number. fallback: any value. Returns: what's saved, or fallback.
int32_t nvs_util_load_i32(const char *name, const char *key, int32_t fallback);

// Saves a whole number. value: any. Returns: ESP_OK, or the NVS error, which is logged.
esp_err_t nvs_util_save_i32(const char *name, const char *key, int32_t value);

// Reads a small number. fallback: any value. Returns: what's saved, or fallback.
uint8_t nvs_util_load_u8(const char *name, const char *key, uint8_t fallback);

// Saves a small number. value: any. Returns: ESP_OK, or the NVS error, which is logged.
esp_err_t nvs_util_save_u8(const char *name, const char *key, uint8_t value);
