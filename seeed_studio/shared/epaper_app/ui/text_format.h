// seeed_studio/shared/epaper_app/ui/text_format.h
// Purpose:
//   Turns raw values and times into the text the pages show.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <time.h>

// A raw value in the user's unit, number and unit separately.
// id: measurement or tile ID. raw: SenseCAP's unit. raw_unit: its name.
// number/size: receives the number. Returns: the unit, "" if none; valid while raw_unit is.
const char *text_value(const char *id, double raw, const char *raw_unit, char *number, size_t size);

// The same as one string, e.g. "12.3 kn" or "64%". out/size: destination.
// Returns: nothing (void).
void text_value_unit(const char *id, double raw, const char *raw_unit, char *out, size_t size);

// A forecast temperature as a whole number with a degree sign, or an em dash for
// FORECAST_NONE. fahrenheit: °F. Returns: nothing (void).
void text_forecast_temp(int16_t fahrenheit, char *out, size_t size);

// "HH:MM" local time. offset: seconds east of UTC. Returns: nothing (void).
void text_time(int64_t t, long offset, char *out, size_t size);

// The time, with the short date in front unless it's today.
// t, now: Unix seconds. Returns: nothing (void).
void text_when(int64_t t, time_t now, long offset, char *out, size_t size);
