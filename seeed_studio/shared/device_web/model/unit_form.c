// seeed_studio/shared/device_web/model/unit_form.c
// Purpose:
//   Implementation of model/unit_form.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "model/unit_form.h"

#include "format/i18n.h"
#include "model/web_form.h"

// See unit_form.h.
const char *const UNIT_FORM_TEMPERATURE[UNIT_FORM_TEMPERATURE_COUNT] = {"celsius", "fahrenheit"};
const char *const UNIT_FORM_PRESSURE[UNIT_FORM_PRESSURE_COUNT] = {"inHg", "mmHg", "hPa"};
const char *const UNIT_FORM_SPEED[UNIT_FORM_SPEED_COUNT] = {"metersPerSecond", "knots", "mph", "kph", "smootsPerFortnight"};
const char *const UNIT_FORM_RAIN[UNIT_FORM_RAIN_COUNT] = {"mm", "in", "smoots"};
// Names shown for them, in the same order. Symbols, so not translated.
static const char *const TEMPERATURE[] = {"\xC2\xB0" "C", "\xC2\xB0" "F"};
static const char *const PRESSURE[] = {"inHg", "mmHg", "hPa"};
static const char *const SPEED[] = {"m/s", "kn", "mph", "km/h", "smoots/fortnight"};
static const char *const RAIN[] = {"mm", "in", "smoots"};

// See unit_form.h.
void unit_form_write(html_t *page, const unit_preferences_t *units)
{
    html_add(page, "<h2>%</h2>", tr("Units"));
    html_choice(page, tr("Temperature"), "temperature", UNIT_FORM_TEMPERATURE, TEMPERATURE, UNIT_FORM_TEMPERATURE_COUNT, (int)units->temperature);
    html_choice(page, tr("Pressure"), "pressure", UNIT_FORM_PRESSURE, PRESSURE, UNIT_FORM_PRESSURE_COUNT, (int)units->pressure);
    html_choice(page, tr("Wind Speed"), "speed", UNIT_FORM_SPEED, SPEED, UNIT_FORM_SPEED_COUNT, (int)units->speed);
    html_choice(page, tr("Rainfall"), "rain", UNIT_FORM_RAIN, RAIN, UNIT_FORM_RAIN_COUNT, (int)units->rain);
}

// See unit_form.h.
void unit_form_read(const char *body, unit_preferences_t *units)
{
    units->temperature = (unit_temperature_t)web_form_choice(body, "temperature", UNIT_FORM_TEMPERATURE, UNIT_FORM_TEMPERATURE_COUNT, (int)units->temperature);
    units->pressure = (unit_pressure_t)web_form_choice(body, "pressure", UNIT_FORM_PRESSURE, UNIT_FORM_PRESSURE_COUNT, (int)units->pressure);
    units->speed = (unit_speed_t)web_form_choice(body, "speed", UNIT_FORM_SPEED, UNIT_FORM_SPEED_COUNT, (int)units->speed);
    units->rain = (unit_rain_t)web_form_choice(body, "rain", UNIT_FORM_RAIN, UNIT_FORM_RAIN_COUNT, (int)units->rain);
}
