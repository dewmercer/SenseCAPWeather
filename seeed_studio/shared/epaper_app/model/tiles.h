// seeed_studio/shared/epaper_app/model/tiles.h
// Purpose:
//   Puts the snapshot's tiles in the user's order.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "model/snapshot.h"

// Tile IDs that aren't SenseCAP measurements.
#define TILE_ID_TEMPERATURE "4097"           // the Dashboard's large figure
#define TILE_ID_AIR_QUALITY "air_quality"
#define TILE_ID_INDOOR_TEMP "indoor_temp"
#define TILE_ID_INDOOR_HUMIDITY "indoor_humidity"

// Where an ID is in the saved order. Returns: 0-based position, or -1.
typedef int (*tiles_rank_fn)(const char *id);
// Whether the user hid an ID. Returns: true if hidden.
typedef bool (*tiles_hidden_fn)(const char *id);

// Drops hidden tiles and sorts the rest: the saved order first, then
// measurements in the app's usual order, air quality, and the indoor sensor.
// The temperature is never dropped, because the Dashboard always shows it.
// tiles: sorted in place. count: valid entries.
// saved, hidden: the user's settings; must not be NULL.
// Returns: the number of tiles left, at the front of the array.
size_t tiles_arrange(snapshot_tile_t *tiles, size_t count, tiles_rank_fn saved, tiles_hidden_fn hidden);

// Copies arranged tiles into the snapshot, keeping the temperature even if
// there are more than SNAPSHOT_TILES_MAX.
// tiles/count: from tiles_arrange(). out: its tiles are replaced.
// Returns: nothing (void).
void tiles_store(const snapshot_tile_t *tiles, size_t count, snapshot_t *out);
