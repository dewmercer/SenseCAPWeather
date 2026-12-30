// seeed_studio/indicator/main/ui/web_settings.h
// Purpose:
//   The Indicator's part of the web settings page: its fields, and reading them.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include "format/wind_arrows.h"
#include "storage/brightness_store.h"
#include "storage/screen_timeout_store.h"
#include "storage/theme_store.h"
#include "storage/unit_preferences_store.h"
#include "ui/html.h"

// The settings the page changes: those of ui/settings_screen.h, except the tile order.
typedef struct {
    unit_preferences_t units;
    app_theme_t theme;
    screen_timeout_t timeout;
    brightness_level_t brightness;
    night_dim_t night;
    wind_arrow_convention_t arrows;
} web_settings_values_t;

// Adds the fields. page: the page. values: the current settings. Returns: nothing (void).
void web_settings_write(html_t *page, const web_settings_values_t *values);

// Reads them from a posted form. Fields that are missing or not one of the
// choices keep their value. body: as for web_form_value(). values: the current
// settings, updated. Returns: nothing (void).
void web_settings_read(const char *body, web_settings_values_t *values);
