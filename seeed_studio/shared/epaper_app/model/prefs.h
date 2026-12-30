// seeed_studio/shared/epaper_app/model/prefs.h
// Purpose:
//   The settings a phone sends at pairing, and parsing of that message.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "format/wind_arrows.h"
#include "storage/unit_preferences_store.h"

// The "sensecap-prefs" message is one JSON object:
//   {"temperature":"fahrenheit","pressure":"inHg","speed":"knots","rain":"mm",
//    "tileOrder":"4097,4105","hiddenTiles":"4099","forecastModel":"automatic",
//    "windArrowConvention":"from"}
// Values are the raw strings the phone apps save. Every field is optional.
// Storing the result is the caller's job, so this file is host-testable.

// Longest message accepted, bytes. Bluetooth limits one value to 512.
#define PREFS_MESSAGE_MAX 512

// Number of choices in each list below.
#define PREFS_TEMPERATURE_COUNT 2
#define PREFS_PRESSURE_COUNT 3
#define PREFS_SPEED_COUNT 5
#define PREFS_RAIN_COUNT 3
#define PREFS_MODEL_COUNT 8

// Raw unit names used by the phone apps and the web page, each in its enum's order.
extern const char *const PREFS_TEMPERATURE[PREFS_TEMPERATURE_COUNT];
extern const char *const PREFS_PRESSURE[PREFS_PRESSURE_COUNT];
extern const char *const PREFS_SPEED[PREFS_SPEED_COUNT];
extern const char *const PREFS_RAIN[PREFS_RAIN_COUNT];
// Open-Meteo model ids the phone apps offer (ForecastModel.swift).
extern const char *const PREFS_MODELS[PREFS_MODEL_COUNT];

// Parsed settings.
typedef struct {
    unit_preferences_t units;           // display units
    char tile_order[PREFS_MESSAGE_MAX]; // comma-joined tile IDs, or ""
    char hidden[PREFS_MESSAGE_MAX];     // comma-joined tile IDs, or ""
    char forecast_model[24];            // Open-Meteo model id, or "" for automatic
    wind_arrow_convention_t wind_arrows; // which way wind arrows point
} prefs_t;

// Fills in the defaults: °F, inHg, knots, mm, default tile order, automatic
// forecast, arrows showing where the wind comes from.
// out: must not be NULL. Returns: nothing (void).
void prefs_defaults(prefs_t *out);

// Parses a message. Missing or unrecognised values keep their defaults.
// json: message bytes, not necessarily NUL-terminated. length: its size.
// out: set to defaults, then updated; must not be NULL.
// Returns: false if it's empty, too long or not a JSON object.
bool prefs_parse(const char *json, size_t length, prefs_t *out);

// Takes the next ID off a comma-joined list.
// cursor: position in the list, advanced past the ID. out/size: receives it.
// Returns: true if an ID was read; IDs too long for `out` are skipped.
bool prefs_next_id(const char **cursor, char *out, size_t size);
