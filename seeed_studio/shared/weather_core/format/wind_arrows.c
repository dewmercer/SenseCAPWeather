// seeed_studio/shared/weather_core/format/wind_arrows.c
// Purpose:
//   Implementation of format/wind_arrows.h: arrow rotation, circular averaging, speed bands,
//   and bucketing a direction series into a handful of arrows.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "format/wind_arrows.h"

#include <math.h>

// Speed band edges in m/s (calm / light / moderate / strong), ascending; the same edges the
// other platforms colour their arrows by. See wind_arrows.h.
const double WIND_ARROWS_BAND_EDGES_MPS[WIND_ARROWS_BAND_COUNT - 1] = {1.5, 5.5, 10.8};

// Degrees-to-radians factor. Fixed.
#define DEG_TO_RAD 0.017453292519943295
// Radians-to-degrees factor. Fixed.
#define RAD_TO_DEG 57.29577951308232

// See wind_arrows.h.
double wind_arrows_normalized(double degrees)
{
    double wrapped = fmod(degrees, 360.0);
    return wrapped < 0 ? wrapped + 360.0 : wrapped;
}

// See wind_arrows.h.
double wind_arrows_rotation(wind_arrow_convention_t convention, double wind_direction_degrees)
{
    return wind_arrows_normalized(convention == WIND_ARROWS_FROM ? wind_direction_degrees
                                                                 : wind_direction_degrees + 180.0);
}

// See wind_arrows.h.
bool wind_arrows_circular_mean(const double *degrees, size_t count, double *out_mean)
{
    if (count == 0) {
        return false;
    }
    double x = 0, y = 0;
    for (size_t i = 0; i < count; i++) {
        x += cos(degrees[i] * DEG_TO_RAD);
        y += sin(degrees[i] * DEG_TO_RAD);
    }
    if (hypot(x, y) <= 1e-9) {
        return false;
    }
    *out_mean = wind_arrows_normalized(atan2(y, x) * RAD_TO_DEG);
    return true;
}

// See wind_arrows.h.
double wind_arrows_needle_scale(bool has_speed, double mps)
{
    if (!has_speed) {
        return WIND_ARROWS_NEEDLE_UNKNOWN_SCALE;
    }
    double fraction = mps / WIND_ARROWS_NEEDLE_FULL_SIZE_MPS;
    if (fraction < 0) fraction = 0;
    if (fraction > 1) fraction = 1;
    return WIND_ARROWS_NEEDLE_MIN_SCALE + (1 - WIND_ARROWS_NEEDLE_MIN_SCALE) * fraction;
}

// See wind_arrows.h.
int wind_arrows_speed_band(double mps)
{
    int band = 0;
    for (int i = 0; i < WIND_ARROWS_BAND_COUNT - 1; i++) {
        if (mps >= WIND_ARROWS_BAND_EDGES_MPS[i]) band++;
    }
    return band;
}

// Which bucket a time belongs to; the window's final instant belongs to the last bucket.
// time: a time inside [start, start + span]. start: window start. width: bucket width in
// seconds, > 0. buckets: bucket count, >= 1. Returns: a bucket index in [0, buckets - 1].
static size_t bucket_of(time_t time, time_t start, double width, size_t buckets)
{
    size_t index = (size_t)((double)(time - start) / width);
    return index >= buckets ? buckets - 1 : index;
}

// See wind_arrows.h.
size_t wind_arrows_build(const sensecap_history_point_t *directions, size_t direction_count,
                         const sensecap_history_point_t *speeds, size_t speed_count, time_t start, time_t end,
                         size_t bucket_count, wind_arrow_t *out, size_t max_arrows)
{
    if (max_arrows > WIND_ARROWS_MAX) max_arrows = WIND_ARROWS_MAX;
    if (bucket_count < 1) bucket_count = 1;
    if (bucket_count > max_arrows) bucket_count = max_arrows;
    double span = (double)(end - start);
    if (span < 1.0) span = 1.0;
    double width = span / (double)bucket_count;

    // Per-bucket running sums: the direction's unit vector (for the circular mean), the first
    // direction seen (the fallback if the vectors cancel out), and the speed total.
    double sum_x[WIND_ARROWS_MAX] = {0}, sum_y[WIND_ARROWS_MAX] = {0}, first_deg[WIND_ARROWS_MAX] = {0};
    double speed_sum[WIND_ARROWS_MAX] = {0};
    size_t dir_n[WIND_ARROWS_MAX] = {0}, speed_n[WIND_ARROWS_MAX] = {0};

    for (size_t i = 0; i < direction_count; i++) {
        if (directions[i].time < start || directions[i].time > end) continue;
        size_t b = bucket_of(directions[i].time, start, width, bucket_count);
        if (dir_n[b]++ == 0) first_deg[b] = wind_arrows_normalized(directions[i].value);
        sum_x[b] += cos(directions[i].value * DEG_TO_RAD);
        sum_y[b] += sin(directions[i].value * DEG_TO_RAD);
    }
    for (size_t i = 0; i < speed_count; i++) {
        if (speeds[i].time < start || speeds[i].time > end) continue;
        size_t b = bucket_of(speeds[i].time, start, width, bucket_count);
        speed_sum[b] += speeds[i].value;
        speed_n[b]++;
    }

    size_t written = 0;
    for (size_t b = 0; b < bucket_count; b++) {
        if (dir_n[b] == 0) continue;
        wind_arrow_t *arrow = &out[written++];
        arrow->degrees = hypot(sum_x[b], sum_y[b]) <= 1e-9
                             ? first_deg[b]
                             : wind_arrows_normalized(atan2(sum_y[b], sum_x[b]) * RAD_TO_DEG);
        arrow->time = start + (time_t)(((double)b + 0.5) * width);
        arrow->has_speed = speed_n[b] > 0;
        arrow->speed_mps = arrow->has_speed ? speed_sum[b] / (double)speed_n[b] : 0.0;
    }
    return written;
}

// See wind_arrows.h.
int wind_arrows_nearest(const sensecap_history_point_t *points, size_t count, time_t time)
{
    int best = -1;
    double best_gap = 0;
    for (size_t i = 0; i < count; i++) {
        double gap = fabs((double)(points[i].time - time));
        if (best < 0 || gap < best_gap) {
            best = (int)i;
            best_gap = gap;
        }
    }
    return best;
}

// See wind_arrows.h.
size_t wind_arrows_trail(const sensecap_history_point_t *points, size_t count, time_t at, time_t span_s,
                         double *out_degrees, size_t max_trail)
{
    if (max_trail > WIND_ARROWS_TRAIL_MAX) max_trail = WIND_ARROWS_TRAIL_MAX;
    if (span_s <= 0 || max_trail == 0) return 0;
    size_t first = count, last = 0; // index range of readings in [at - span_s, at)
    for (size_t i = 0; i < count; i++) {
        if (points[i].time >= at - span_s && points[i].time < at) {
            if (first == count) first = i;
            last = i;
        }
    }
    if (first == count) return 0;
    size_t available = last - first + 1;
    size_t take = available < max_trail ? available : max_trail;
    for (size_t k = 0; k < take; k++) {
        // Evenly spread across the range, oldest first, ending on its newest reading.
        size_t pick = take == 1 ? last : first + (k * (available - 1)) / (take - 1);
        out_degrees[k] = points[pick].value;
    }
    return take;
}
