// seeed_studio/shared/epaper_app/model/snapshot.c
// Purpose:
//   Implementation of model/snapshot.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "model/snapshot.h"

#include <math.h>
#include <string.h>

// Seconds the charts cover. Fixed at 24 hours.
#define WINDOW_S (24 * 60 * 60)
// Counts between the lowest and highest value of a series; fits int16_t.
#define SERIES_COUNTS 30000

// See snapshot.h.
void snapshot_series_build(const sensecap_history_point_t *points, size_t count, time_t end, snapshot_series_t *out)
{
    memset(out, 0, sizeof(*out));
    double slot_value[SNAPSHOT_SERIES_POINTS];
    bool slot_set[SNAPSHOT_SERIES_POINTS] = {false};
    const time_t start = end - WINDOW_S;
    double low = 0, high = 0;
    for (size_t i = 0; i < count; i++) {
        if (points[i].time <= start || points[i].time > end) continue;
        int slot = (int)((points[i].time - start - 1) / (WINDOW_S / SNAPSHOT_SERIES_POINTS));
        slot_value[slot] = points[i].value;
        slot_set[slot] = true;
    }
    for (int i = 0; i < SNAPSHOT_SERIES_POINTS; i++) {
        if (!slot_set[i]) continue;
        if (!out->valid || slot_value[i] < low) low = slot_value[i];
        if (!out->valid || slot_value[i] > high) high = slot_value[i];
        out->valid = true;
    }
    out->base = (float)low;
    out->step = (float)((high - low) / SERIES_COUNTS);
    for (int i = 0; i < SNAPSHOT_SERIES_POINTS; i++) {
        if (!slot_set[i]) out->v[i] = SNAPSHOT_GAP;
        else out->v[i] = high > low ? (int16_t)lround((slot_value[i] - low) / (high - low) * SERIES_COUNTS) : 0;
    }
}

// See snapshot.h.
bool snapshot_series_value(const snapshot_series_t *series, int i, double *out)
{
    if (!series->valid || series->v[i] == SNAPSHOT_GAP) return false;
    *out = (double)series->base + (double)series->v[i] * (double)series->step;
    return true;
}

// See snapshot.h.
void snapshot_arrows_build(const sensecap_history_point_t *directions, size_t direction_count,
                           const sensecap_history_point_t *speeds, size_t speed_count, time_t end, snapshot_t *out)
{
    wind_arrow_t arrows[SNAPSHOT_ARROWS];
    const time_t start = end - WINDOW_S;
    size_t n = wind_arrows_build(directions, direction_count, speeds, speed_count, start, end, SNAPSHOT_ARROWS, arrows,
                                 SNAPSHOT_ARROWS);
    out->arrow_count = (uint8_t)n;
    for (size_t i = 0; i < n; i++) {
        int slot = (int)((arrows[i].time - start) / (WINDOW_S / SNAPSHOT_ARROWS));
        out->arrows[i] = (snapshot_arrow_t){
            .degrees = (int16_t)((int)lround(arrows[i].degrees) % 360),
            .band = (int8_t)(arrows[i].has_speed ? wind_arrows_speed_band(arrows[i].speed_mps) : -1),
            .slot = (uint8_t)(slot < 0 ? 0 : slot >= SNAPSHOT_ARROWS ? SNAPSHOT_ARROWS - 1 : slot),
        };
    }
}

// See snapshot.h.
const snapshot_tile_t *snapshot_tile(const snapshot_t *snapshot, const char *id)
{
    for (int i = 0; i < snapshot->tile_count; i++) {
        if (strcmp(snapshot->tiles[i].id, id) == 0) return &snapshot->tiles[i];
    }
    return NULL;
}
