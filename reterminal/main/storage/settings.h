// reterminal/main/storage/settings.h
// Purpose:
//   Saves the settings a phone sends at pairing.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stddef.h>

#include "esp_err.h"
#include "model/prefs.h"

// Saves every setting, replacing the ones before. They take effect at once.
// prefs: must not be NULL. Returns: ESP_OK, or the first storage error.
esp_err_t settings_apply(const prefs_t *prefs);

// Reads the chosen Open-Meteo model.
// out/size: receives its id, or "" for automatic. Returns: nothing (void).
void settings_forecast_model(char *out, size_t size);
