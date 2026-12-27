// reterminal/main/model/prefs.c
// Purpose:
//   Implementation of model/prefs.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "model/prefs.h"

#include <stdio.h>
#include <string.h>

#include "cJSON.h"

// Raw unit names used by the phone apps, each in its enum's order.
static const char *const TEMPERATURE[] = {"celsius", "fahrenheit"};
static const char *const PRESSURE[] = {"inHg", "mmHg", "hPa"};
static const char *const SPEED[] = {"metersPerSecond", "knots", "mph", "kph", "smootsPerFortnight"};
static const char *const RAIN[] = {"mm", "in", "smoots"};
static const char *const ARROWS[] = {"from", "to"};
// Open-Meteo model ids the phone apps offer (ForecastModel.swift).
static const char *const MODELS[] = {"best_match", "ecmwf_ifs025", "gfs_seamless", "icon_seamless",
                                     "gem_seamless", "meteofrance_seamless", "ukmo_seamless", "jma_seamless"};

// Number of entries in one of the arrays above.
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

// The index of a field's value in a list of names.
// root: the message. key: field. names/count: allowed values.
// fallback: result if the field is missing or not in the list.
// Returns: an index into names, or fallback.
static int choice(const cJSON *root, const char *key, const char *const *names, int count, int fallback)
{
    const char *value = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root, key));
    for (int i = 0; value != NULL && i < count; i++) {
        if (strcmp(value, names[i]) == 0) return i;
    }
    return fallback;
}

// Copies a text field, leaving `out` alone if it's missing or too long.
// root, key: as above. out/size: destination. Returns: nothing (void).
static void copy_text(const cJSON *root, const char *key, char *out, size_t size)
{
    const char *value = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root, key));
    if (value != NULL && strlen(value) < size) strcpy(out, value);
}

// See prefs.h.
void prefs_defaults(prefs_t *out)
{
    memset(out, 0, sizeof(*out));
    out->units = (unit_preferences_t){UNIT_TEMPERATURE_FAHRENHEIT, UNIT_PRESSURE_INHG, UNIT_SPEED_KNOTS, UNIT_RAIN_MM};
    out->wind_arrows = WIND_ARROWS_FROM;
}

// See prefs.h.
bool prefs_parse(const char *json, size_t length, prefs_t *out)
{
    prefs_defaults(out);
    if (json == NULL || length == 0 || length > PREFS_MESSAGE_MAX) return false;
    cJSON *root = cJSON_ParseWithLength(json, length);
    bool ok = cJSON_IsObject(root);
    if (ok) {
        unit_preferences_t *u = &out->units;
        u->temperature = (unit_temperature_t)choice(root, "temperature", TEMPERATURE, COUNT(TEMPERATURE), (int)u->temperature);
        u->pressure = (unit_pressure_t)choice(root, "pressure", PRESSURE, COUNT(PRESSURE), (int)u->pressure);
        u->speed = (unit_speed_t)choice(root, "speed", SPEED, COUNT(SPEED), (int)u->speed);
        u->rain = (unit_rain_t)choice(root, "rain", RAIN, COUNT(RAIN), (int)u->rain);
        out->wind_arrows = (wind_arrow_convention_t)choice(root, "windArrowConvention", ARROWS, COUNT(ARROWS), WIND_ARROWS_FROM);
        int model = choice(root, "forecastModel", MODELS, COUNT(MODELS), -1);
        if (model >= 0) strcpy(out->forecast_model, MODELS[model]);
        copy_text(root, "tileOrder", out->tile_order, sizeof(out->tile_order));
        copy_text(root, "hiddenTiles", out->hidden, sizeof(out->hidden));
    }
    cJSON_Delete(root);
    return ok;
}

// See prefs.h.
bool prefs_next_id(const char **cursor, char *out, size_t size)
{
    while (**cursor != '\0') {
        size_t length = strcspn(*cursor, ",");
        const char *id = *cursor;
        *cursor += length + (id[length] == ',');
        if (length > 0 && length < size) {
            memcpy(out, id, length);
            out[length] = '\0';
            return true;
        }
    }
    return false;
}
