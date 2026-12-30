// seeed_studio/shared/epaper_app/ui/text_format.c
// Purpose:
//   Implementation of ui/text_format.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "ui/text_format.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "format/forecast.h"
#include "format/i18n.h"
#include "format/unit_preferences.h"

// See text_format.h.
const char *text_value(const char *id, double raw, const char *raw_unit, char *number, size_t size)
{
    double value;
    const char *unit;
    unit_preferences_apply(id, raw, raw_unit, &value, &unit);
    const bool rain = strcmp(id, "4213") == 0 || strcmp(id, "4113") == 0;
    const bool temperature = strstr(unit, "\xC2\xB0" "C") != NULL || strstr(unit, "\xC2\xB0" "F") != NULL;
    int decimals = rain ? unit_preferences_rain_decimals() : strcmp(unit, "inHg") == 0 ? 2 : 1;
    // Everything else drops a ".0": 64%, 225 degrees, AQI 42.
    if (!rain && !temperature && decimals == 1 && fabs(value - round(value)) < 0.05) decimals = 0;
    if (fabs(value) < 0.5 * pow(10, -decimals)) value = 0; // no "-0.0"
    snprintf(number, size, "%.*f", decimals, value);
    return unit;
}

// See text_format.h.
void text_value_unit(const char *id, double raw, const char *raw_unit, char *out, size_t size)
{
    char number[24];
    const char *unit = text_value(id, raw, raw_unit, number, sizeof(number));
    const bool tight = unit[0] == '\0' || strcmp(unit, "%") == 0 || strcmp(unit, "\xC2\xB0") == 0;
    snprintf(out, size, tight ? "%s%s" : "%s %s", number, unit);
}

// See text_format.h.
void text_forecast_temp(int16_t fahrenheit, char *out, size_t size)
{
    if (fahrenheit == FORECAST_NONE) {
        snprintf(out, size, "\xE2\x80\x94");
        return;
    }
    double value;
    const char *unit;
    unit_preferences_apply("4097", (fahrenheit - 32) * 5.0 / 9.0, "", &value, &unit);
    snprintf(out, size, "%ld\xC2\xB0", lround(value));
}

// See text_format.h.
void text_time(int64_t t, long offset, char *out, size_t size)
{
    int minutes = (int)(((t + offset) % 86400 + 86400) % 86400 / 60);
    snprintf(out, size, "%02d:%02d", minutes / 60, minutes % 60);
}

// See text_format.h.
void text_when(int64_t t, time_t now, long offset, char *out, size_t size)
{
    char clock[8];
    text_time(t, offset, clock, sizeof(clock));
    if ((t + offset) / 86400 == ((int64_t)now + offset) / 86400) {
        snprintf(out, size, "%s", clock);
        return;
    }
    time_t local = (time_t)(t + offset);
    struct tm tm;
    gmtime_r(&local, &tm);
    char date[24];
    i18n_format_month_day(tm.tm_mon, tm.tm_mday, -1, date, sizeof(date));
    snprintf(out, size, "%s %s", date, clock);
}
