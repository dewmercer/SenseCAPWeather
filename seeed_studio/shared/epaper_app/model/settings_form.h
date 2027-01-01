// seeed_studio/shared/epaper_app/model/settings_form.h
// Purpose:
//   The settings an e-paper display's web page changes, and reading its form.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>

#include "model/charts.h"
#include "model/page_order.h"
#include "model/schedule.h"
#include "storage/unit_preferences_store.h"

// The settings one form changes together.
typedef struct {
    unit_preferences_t units;
    char model[24]; // Open-Meteo model id, or "" for automatic
    charts_t charts;
    refresh_t refresh;
    page_order_t pages;
    bool always_on; // stay awake as on USB power; offered only with the profile's always_on_option
} web_settings_t;

// Reads the order of the pages, from fields page1 to page4 holding page_t values.
// body: as for web_form_value(). order: the current one, updated. Returns: false, leaving
// order alone, if a page is chosen twice, missing or not one that can be moved.
bool web_form_pages(const char *body, page_order_t *order);

// Reads the settings form, except for the order of the pages. Fields that are missing or not one of the choices
// keep their value. body: as for web_form_value(). settings: the current ones, updated.
// Returns: false, leaving settings alone, if it has the charts' fields but no chart was chosen.
bool web_form_settings(const char *body, web_settings_t *settings);
