// seeed_studio/shared/device_web/model/unit_form.h
// Purpose:
//   The display units on the web settings page: their names in a form, and
//   the fields that choose them.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include "storage/unit_preferences_store.h"
#include "ui/html.h"

// Number of choices of each unit.
#define UNIT_FORM_TEMPERATURE_COUNT 2
#define UNIT_FORM_PRESSURE_COUNT 3
#define UNIT_FORM_SPEED_COUNT 5
#define UNIT_FORM_RAIN_COUNT 3

// Raw unit names used by the phone apps and the web page, each in its enum's order.
extern const char *const UNIT_FORM_TEMPERATURE[UNIT_FORM_TEMPERATURE_COUNT];
extern const char *const UNIT_FORM_PRESSURE[UNIT_FORM_PRESSURE_COUNT];
extern const char *const UNIT_FORM_SPEED[UNIT_FORM_SPEED_COUNT];
extern const char *const UNIT_FORM_RAIN[UNIT_FORM_RAIN_COUNT];

// Adds a heading and the four lists. page: the page. units: the current ones.
// Returns: nothing (void).
void unit_form_write(html_t *page, const unit_preferences_t *units);

// Reads them from a posted form. Fields that are missing or not one of the
// choices keep their value. body: as for web_form_value(). units: the current
// ones, updated. Returns: nothing (void).
void unit_form_read(const char *body, unit_preferences_t *units);
