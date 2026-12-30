// seeed_studio/shared/weather_core/format/iso_time.h
// Purpose:
//   Parses the ISO 8601 timestamps SenseCAP, NWS and Open-Meteo send, UTC offset included.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

// Pure C: no ESP-IDF, and independent of the process time zone.

// Days from 1970-01-01 to a calendar date (proleptic Gregorian).
// year: any year. month: 1-12. day: 1-31.
// Returns: the day number; negative before 1970.
int32_t iso_time_days(int year, int month, int day);

// Parses "YYYY-MM-DD", optionally followed by "THH:MM", ":SS", a fraction
// (ignored) and "Z" or "+HH:MM"/"-HH:MM". With no zone the time is taken as UTC.
// text: NUL-terminated; NULL fails.
// out_utc: receives Unix seconds (UTC); may be NULL.
// out_local_day: receives the day number of the date as written, that is, the
// local calendar day at the place the timestamp is for; may be NULL.
// Returns: true on success; false (outputs untouched) if malformed.
bool iso_time_parse(const char *text, time_t *out_utc, int32_t *out_local_day);

// Parses a timestamp when only the moment matters.
// text: as for iso_time_parse(). Returns: Unix seconds (UTC), or 0 if malformed.
time_t iso_time_utc(const char *text);
