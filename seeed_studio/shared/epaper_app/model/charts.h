// seeed_studio/shared/epaper_app/model/charts.h
// Purpose:
//   The charts the Charts page can show, and the user's choice of them.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdint.h>

// Most charts on the page.
#define CHARTS_MAX 4
// Longest saved choice, bytes including the NUL: CHARTS_MAX four-digit IDs and commas.
#define CHARTS_TEXT_MAX (CHARTS_MAX * 5)

// The charts on offer.
typedef enum {
    CHART_TEMPERATURE = 0,
    CHART_HUMIDITY,
    CHART_PRESSURE,
    CHART_RAIN,
    CHART_WIND,
    CHART_GUST,
    CHART_LIGHT,
    CHART_UV,
    CHART_KINDS, // number of charts on offer; not a chart
} chart_kind_t;

// What a chart shows.
typedef struct {
    const char *id;    // SenseCAP measurement ID
    const char *title; // English; translate with tr()
    const char *unit;  // SenseCAP's raw unit
} chart_info_t;

// Every chart, indexed by chart_kind_t.
extern const chart_info_t CHARTS[CHART_KINDS];

// The user's choice.
typedef struct {
    uint8_t count;            // 1..CHARTS_MAX
    uint8_t kind[CHARTS_MAX]; // chart_kind_t values in display order, no repeats
} charts_t;

// The choice before the user makes one: temperature, pressure, rain and wind.
// Takes no arguments. Returns: that choice.
charts_t charts_default(void);

// Reads a choice. Unknown IDs, repeats and any past CHARTS_MAX are left out.
// text: comma-joined measurement IDs; must not be NULL.
// Returns: the choice; its count is 0 if nothing usable was named.
charts_t charts_parse(const char *text);

// Writes a choice in the form charts_parse() reads.
// charts: must be valid. out: receives it. Returns: nothing (void).
void charts_format(const charts_t *charts, char out[CHARTS_TEXT_MAX]);
