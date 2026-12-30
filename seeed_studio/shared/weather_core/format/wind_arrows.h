// seeed_studio/shared/weather_core/format/wind_arrows.h
// Purpose:
//   The Wind Direction history chart's arrow strip and compass: which way an arrow points
//   (where the wind comes FROM, or goes TO) and the maths that turns a long series of
//   direction readings into a few arrows (circular averaging). Pure C — no ESP-IDF or LVGL —
//   so host_tests/ can check it. Port of ios/SenseCAP_Weather/Models/WindArrows.swift.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <time.h>

#include "net/sensecap_client.h"

// Which way a wind arrow points.
typedef enum {
    // The arrow points at the wind's source (the meteorological convention: a north wind
    // points up). The default.
    WIND_ARROWS_FROM = 0,
    // The arrow points the way the wind is blowing.
    WIND_ARROWS_TO = 1,
} wind_arrow_convention_t;

// Number of speed bands the arrows are coloured by: calm, light, moderate, strong. Fixed at 4.
#define WIND_ARROWS_BAND_COUNT 4

// Edges between those bands, in m/s, ascending (so WIND_ARROWS_BAND_COUNT - 1 of them): below
// the first is calm, then light, moderate, strong.
extern const double WIND_ARROWS_BAND_EDGES_MPS[WIND_ARROWS_BAND_COUNT - 1];

// Most arrows wind_arrows_build() will produce. Fixed at 24.
#define WIND_ARROWS_MAX 24

// Most earlier readings the compass's rim trail shows. Fixed at 10.
#define WIND_ARROWS_TRAIL_MAX 10

// One arrow on the strip: a stretch of the history boiled down to a single direction.
typedef struct {
    // The middle of the stretch of time this arrow summarises, seconds since the epoch (UTC).
    time_t time;
    // Circular mean of the stretch's directions, in [0, 360): the bearing the wind blew FROM.
    double degrees;
    // Whether any speed reading fell in the stretch.
    bool has_speed;
    // Mean wind speed over the stretch in m/s; only meaningful when has_speed.
    double speed_mps;
} wind_arrow_t;

// Wraps a bearing into [0, 360).
// degrees: any finite angle in degrees, negative included.
// Returns: the equivalent bearing in [0, 360).
double wind_arrows_normalized(double degrees);

// The clockwise rotation, from straight up, for an arrow drawn pointing up at 0 degrees.
// convention: which way arrows point.
// wind_direction_degrees: the reported direction, the bearing the wind blows FROM; any finite value.
// Returns: degrees in [0, 360): the direction itself for FROM, the opposite bearing for TO.
double wind_arrows_rotation(wind_arrow_convention_t convention, double wind_direction_degrees);

// The average of several bearings, treating them as angles (350 and 10 average to 0, not 180).
// degrees: bearings in degrees; may be NULL only if count is 0.
// count: number of bearings.
// out_mean: receives the mean in [0, 360) on success; must not be NULL.
// Returns: false (leaving *out_mean untouched) if count is 0 or the bearings cancel out
// exactly (e.g. 0 and 180); true otherwise.
bool wind_arrows_circular_mean(const double *degrees, size_t count, double *out_mean);

// Which speed band a wind speed falls in.
// mps: wind speed in m/s; any value (negatives count as calm).
// Returns: 0 (calm) up to WIND_ARROWS_BAND_COUNT - 1 (strong).
int wind_arrows_speed_band(double mps);

// The wind speed in m/s at which the compass needle reaches full size; faster winds stay full
// size. Must be > 0.
#define WIND_ARROWS_NEEDLE_FULL_SIZE_MPS 8.0
// The needle's size, as a fraction of full size, when the wind is calm. In (0, 1).
#define WIND_ARROWS_NEEDLE_MIN_SCALE 0.6
// The needle's size, as a fraction of full size, when no wind speed is known. In (0, 1].
#define WIND_ARROWS_NEEDLE_UNKNOWN_SCALE 0.8

// How big the compass needle is drawn for a wind speed: linear from WIND_ARROWS_NEEDLE_MIN_SCALE
// (calm) to 1 at WIND_ARROWS_NEEDLE_FULL_SIZE_MPS.
// has_speed: whether a speed is known. mps: wind speed in m/s, any value (negatives count as calm).
// Returns: a scale in [WIND_ARROWS_NEEDLE_MIN_SCALE, 1], or WIND_ARROWS_NEEDLE_UNKNOWN_SCALE when
// has_speed is false.
double wind_arrows_needle_scale(bool has_speed, double mps);

// Boils a direction series (and its wind-speed series) down to at most max_arrows arrows. The
// window is cut into equal time buckets; each non-empty bucket becomes one arrow at the
// bucket's middle, pointing along the circular mean of its directions, carrying the mean speed
// of the speed readings in the same bucket.
// directions/direction_count: direction readings (degrees), any order.
// speeds/speed_count: wind-speed readings in m/s, any order; speeds may be NULL if speed_count is 0.
// start/end: window, seconds since the epoch; readings outside [start, end] are ignored. end > start.
// bucket_count: how many buckets to cut the window into; clamped to [1, max_arrows].
// out: receives the arrows in time order; must hold at least max_arrows entries.
// max_arrows: capacity of out, [1, WIND_ARROWS_MAX].
// Returns: the number of arrows written (0 if no direction falls in the window).
size_t wind_arrows_build(const sensecap_history_point_t *directions, size_t direction_count,
                         const sensecap_history_point_t *speeds, size_t speed_count, time_t start, time_t end,
                         size_t bucket_count, wind_arrow_t *out, size_t max_arrows);

// The reading closest in time to a moment.
// points/count: readings, any order; count may be 0.
// time: the target time, seconds since the epoch.
// Returns: the index of the nearest point, or -1 if count is 0.
int wind_arrows_nearest(const sensecap_history_point_t *points, size_t count, time_t time);

// The earlier readings behind the compass's rim trail: up to max_trail directions spread evenly
// over the span before a moment, oldest first.
// points/count: direction readings in ascending time order.
// at: the moment the compass is showing, seconds since the epoch.
// span_s: how far back the trail reaches, seconds; > 0.
// out_degrees: receives the bearings (as reported); must hold max_trail entries.
// max_trail: capacity, [1, WIND_ARROWS_TRAIL_MAX].
// Returns: how many bearings were written (0 if none fall in [at - span_s, at)).
size_t wind_arrows_trail(const sensecap_history_point_t *points, size_t count, time_t at, time_t span_s,
                         double *out_degrees, size_t max_trail);
