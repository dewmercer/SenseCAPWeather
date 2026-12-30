// seeed_studio/shared/epaper_app/storage/settings.h
// Purpose:
//   Saves the settings that come from a phone at pairing and from the web page.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stddef.h>

#include <stdbool.h>

#include "esp_err.h"
#include "model/charts.h"
#include "model/page_order.h"
#include "model/prefs.h"
#include "model/settings_form.h"

// Saves every setting, replacing the ones before. They take effect at once.
// prefs: must not be NULL. Returns: ESP_OK, or the first storage error.
esp_err_t settings_apply(const prefs_t *prefs);

// Reads the chosen Open-Meteo model.
// out/size: receives its id, or "" for automatic. Returns: nothing (void).
void settings_forecast_model(char *out, size_t size);

// Saves the forecast model. model: its id, or "". Returns: ESP_OK or the NVS error.
esp_err_t settings_save_forecast_model(const char *model);

// Reads the chosen charts. out: receives them, or the default choice. Returns: nothing (void).
void settings_charts(charts_t *out);

// Saves the chosen charts. charts: at least one. Returns: ESP_OK or the NVS error.
esp_err_t settings_save_charts(const charts_t *charts);

// Reads how often to refresh the screen. out: receives it, or the default. Returns: nothing (void).
void settings_refresh(refresh_t *out);

// Saves how often to refresh the screen. refresh: valid intervals. Returns: ESP_OK or the NVS error.
esp_err_t settings_save_refresh(const refresh_t *refresh);

// Reads whether to stay awake as on USB power. Takes no arguments. Returns: the
// choice; false until one is saved.
bool settings_always_on(void);

// Saves it. on: true to stay awake. Returns: ESP_OK or the NVS error.
esp_err_t settings_save_always_on(bool on);

// Reads the order of the pages. out: receives it, or the default. Returns: nothing (void).
void settings_page_order(page_order_t *out);

// Saves the order of the pages. order: must be valid. Returns: ESP_OK or the NVS error.
esp_err_t settings_save_page_order(const page_order_t *order);
