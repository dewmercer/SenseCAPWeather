// seeed_studio/shared/epaper_app/model/tiles.c
// Purpose:
//   Implementation of model/tiles.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "model/tiles.h"

#include <string.h>

#include "format/measurement.h"

// Compares two tiles' places. a, b: must not be NULL. saved: the saved order.
// Returns: true if b belongs before a.
static bool out_of_order(const snapshot_tile_t *a, const snapshot_tile_t *b, tiles_rank_fn saved)
{
    const snapshot_tile_t *pair[2] = {a, b};
    int group[2], rank[2];
    for (int i = 0; i < 2; i++) {
        const char *id = pair[i]->id;
        rank[i] = saved(id);
        group[i] = 0;
        if (rank[i] >= 0) continue;
        group[i] = strcmp(id, TILE_ID_AIR_QUALITY) == 0       ? 2
                   : strcmp(id, TILE_ID_INDOOR_TEMP) == 0     ? 3
                   : strcmp(id, TILE_ID_INDOOR_HUMIDITY) == 0 ? 4
                                                              : 1;
        rank[i] = group[i] == 1 ? measurement_priority_rank(id) : 0;
    }
    return group[0] != group[1] ? group[0] > group[1] : rank[0] > rank[1];
}

// See tiles.h. An insertion sort, so tiles that tie keep SenseCAP's order.
size_t tiles_arrange(snapshot_tile_t *tiles, size_t count, tiles_rank_fn saved, tiles_hidden_fn hidden)
{
    size_t kept = 0;
    for (size_t i = 0; i < count; i++) {
        snapshot_tile_t tile = tiles[i];
        if (strcmp(tile.id, TILE_ID_TEMPERATURE) != 0 && hidden(tile.id)) continue;
        size_t at = kept++;
        for (; at > 0 && out_of_order(&tiles[at - 1], &tile, saved); at--) tiles[at] = tiles[at - 1];
        tiles[at] = tile;
    }
    return kept;
}

// See tiles.h.
void tiles_store(const snapshot_tile_t *tiles, size_t count, snapshot_t *out)
{
    size_t n = count < SNAPSHOT_TILES_MAX ? count : SNAPSHOT_TILES_MAX;
    memcpy(out->tiles, tiles, n * sizeof(*tiles));
    out->tile_count = (uint8_t)n;
    for (size_t i = n; i < count; i++) {
        if (strcmp(tiles[i].id, TILE_ID_TEMPERATURE) == 0) out->tiles[n - 1] = tiles[i];
    }
}
