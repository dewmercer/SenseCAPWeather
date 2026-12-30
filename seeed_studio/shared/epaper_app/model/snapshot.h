// seeed_studio/shared/epaper_app/model/snapshot.h
// Purpose:
//   Everything the pages show, small enough to survive deep sleep in RTC memory.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

#include "format/day_records.h"
#include "format/forecast.h"
#include "format/nws_alerts.h"
#include "format/wind_arrows.h"
#include "format/wind_rose.h"
#include "model/charts.h"
#include "net/sensecap_client.h"

// Points in one chart line: 24 hours at 15 minutes.
#define SNAPSHOT_SERIES_POINTS 96
// Marks a chart point with no reading.
#define SNAPSHOT_GAP INT16_MIN
// Most tiles kept: the large temperature plus the grid.
#define SNAPSHOT_TILES_MAX 14
// Longest tile ID, bytes including the NUL ("indoor_humidity" needs 16).
#define SNAPSHOT_ID_MAX 20
// Changes whenever the layout below does, so data from older firmware is dropped.
#define SNAPSHOT_MAGIC 0x53435732u
// Largest snapshot allowed, bytes; RTC memory is 8 KB.
#define SNAPSHOT_MAX_BYTES 6144
// Arrows on the wind chart.
#define SNAPSHOT_ARROWS 16

// snapshot_tile_t.flags bits.
#define SNAPSHOT_TILE_HAS_RANGE 0x01
#define SNAPSHOT_TILE_HAS_TREND 0x02

// One tile, in SenseCAP's raw units.
typedef struct {
    char id[SNAPSHOT_ID_MAX]; // measurement_id, "air_quality", "indoor_temp" or "indoor_humidity"
    char unit[8];             // raw unit, for measurements the app has no conversion for
    float value;              // current value
    float low, high;          // 24-hour range, if SNAPSHOT_TILE_HAS_RANGE
    float trend_from, trend_to; // 3-hour trend ends, if SNAPSHOT_TILE_HAS_TREND
    uint8_t flags;            // SNAPSHOT_TILE_* bits
} snapshot_tile_t;

// One chart line. A point is base + v * step, or SNAPSHOT_GAP.
typedef struct {
    bool valid;  // false if there is nothing to plot
    float base;  // lowest value
    float step;  // value of one count; 0 for a flat line
    int16_t v[SNAPSHOT_SERIES_POINTS]; // oldest first
} snapshot_series_t;

// One arrow on the wind chart.
typedef struct {
    int16_t degrees; // bearing the wind came from, 0-359
    int8_t band;     // speed band 0..WIND_ARROWS_BAND_COUNT-1, or -1 if unknown
    uint8_t slot;    // position along the chart, 0..SNAPSHOT_ARROWS-1
} snapshot_arrow_t;

// The whole snapshot.
typedef struct {
    uint32_t magic;          // SNAPSHOT_MAGIC once filled in
    int64_t updated;         // Unix seconds of the last successful update
    int64_t reading_time;    // Unix seconds of the newest station reading, or 0
    int32_t utc_offset_s;    // seconds east of UTC at the station
    bool has_position;       // whether the station has a position
    double latitude, longitude; // degrees; valid only with has_position
    uint8_t failures;        // failed updates in a row
    bool has_status;         // whether `status` is filled in
    sensecap_station_status_t status; // station online/battery state

    uint8_t tile_count;      // valid entries in tiles
    snapshot_tile_t tiles[SNAPSHOT_TILES_MAX]; // in display order, hidden ones left out
    nws_alerts_t alerts;     // alerts in force
    forecast_t forecast;     // the Forecast page

    int64_t chart_end;       // Unix seconds at the right edge of the charts
    charts_t charts;         // which charts `series` holds
    snapshot_series_t series[CHARTS_MAX]; // one for each, in its raw unit
    uint8_t arrow_count;     // valid entries in arrows
    snapshot_arrow_t arrows[SNAPSHOT_ARROWS]; // wind direction, oldest first

    station_records_t records; // the Records card
    wind_rose_t rose;        // the Wind Rose card
} snapshot_t;

static_assert(sizeof(snapshot_t) <= SNAPSHOT_MAX_BYTES, "snapshot_t must fit in RTC memory");

// Reduces a history to a chart line. Each point is the last reading in its
// 15-minute slot, so the newest point matches the tile.
// points/count: ascending by time. end: right edge, Unix seconds.
// out: overwritten; must not be NULL. Returns: nothing (void).
void snapshot_series_build(const sensecap_history_point_t *points, size_t count, time_t end, snapshot_series_t *out);

// One chart point's value.
// series: a valid series. i: 0..SNAPSHOT_SERIES_POINTS-1. out: the value.
// Returns: false if there's no reading there.
bool snapshot_series_value(const snapshot_series_t *series, int i, double *out);

// Fills in the wind chart's arrows from the direction and speed histories.
// directions/speeds: ascending by time. end: right edge. out: updated.
// Returns: nothing (void).
void snapshot_arrows_build(const sensecap_history_point_t *directions, size_t direction_count,
                           const sensecap_history_point_t *speeds, size_t speed_count, time_t end, snapshot_t *out);

// Finds a tile. snapshot: must not be NULL. id: tile ID.
// Returns: the tile, or NULL if it isn't there.
const snapshot_tile_t *snapshot_tile(const snapshot_t *snapshot, const char *id);
