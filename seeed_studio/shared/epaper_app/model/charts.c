// seeed_studio/shared/epaper_app/model/charts.c
// Purpose:
//   Implementation of model/charts.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "model/charts.h"

#include <stdbool.h>
#include <string.h>

#include "model/prefs.h"

// See charts.h.
const chart_info_t CHARTS[CHART_KINDS] = {
    [CHART_TEMPERATURE] = {"4097", "Temperature", "\xC2\xB0" "C"},
    [CHART_HUMIDITY] = {"4098", "Humidity", "%"},
    [CHART_PRESSURE] = {"4101", "Barometric Pressure", "Pa"},
    [CHART_RAIN] = {"4213", "Rain (Last 24h)", "mm"},
    [CHART_WIND] = {"4105", "Wind Speed", "m/s"},
    [CHART_GUST] = {"4191", "Peak Wind Gust", "m/s"},
    [CHART_LIGHT] = {"4099", "Light Intensity", "Lux"},
    [CHART_UV] = {"4190", "UV Index", ""},
};

// See charts.h.
charts_t charts_default(void)
{
    return (charts_t){4, {CHART_TEMPERATURE, CHART_PRESSURE, CHART_RAIN, CHART_WIND}};
}

// See charts.h.
charts_t charts_parse(const char *text)
{
    charts_t charts = {0};
    char id[8];
    while (charts.count < CHARTS_MAX && prefs_next_id(&text, id, sizeof(id))) {
        for (int kind = 0; kind < CHART_KINDS; kind++) {
            if (strcmp(id, CHARTS[kind].id) != 0) continue;
            bool repeat = false;
            for (int i = 0; i < charts.count; i++) repeat |= charts.kind[i] == kind;
            if (!repeat) charts.kind[charts.count++] = (uint8_t)kind;
            break;
        }
    }
    return charts;
}

// See charts.h.
void charts_format(const charts_t *charts, char out[CHARTS_TEXT_MAX])
{
    out[0] = '\0';
    for (int i = 0; i < charts->count; i++) {
        if (i > 0) strcat(out, ",");
        strcat(out, CHARTS[charts->kind[i]].id);
    }
}
