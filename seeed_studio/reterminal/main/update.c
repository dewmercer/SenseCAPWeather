// seeed_studio/reterminal/main/update.c
// Purpose:
//   Implementation of update.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "update.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if !BOARD_XIAO75
#include "board/sht4x.h"
#endif
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "format/local_time.h"
#include "format/trend.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "model/tiles.h"
#include "net/air_quality_client.h"
#include "net/forecast_client.h"
#include "net/history_cache.h"
#include "net/nws_alerts_client.h"
#include "net/wifi.h"
#include "storage/records_store.h"
#include "storage/settings.h"
#include "storage/tile_order_store.h"

// Log tag.
static const char *TAG = "update";
// Most readings one station can report; more are dropped.
#define MAX_READINGS 32
// Readings plus air quality and the two indoor tiles.
#define MAX_TILES (MAX_READINGS + 3)
// Longest wait for Wi-Fi, ms.
#define WIFI_TIMEOUT_MS 20000
// Attempts at the first request, which can fail just after joining, and the
// pause between them, ms.
#define ATTEMPTS 3
#define RETRY_MS 3000
// How often the station's position and time zone are looked up again, seconds;
// daily, to follow daylight saving time.
#define POSITION_MAX_AGE_S (24 * 60 * 60)
// How long an old forecast is kept when a new one can't be fetched, seconds.
#define FORECAST_MAX_AGE_S (6 * 60 * 60)

// The histories the pages always need: temperature, humidity, pressure, wind
// direction, wind speed, gusts and rain. A chosen chart may add its own.
static const char *const HISTORY_IDS[] = {"4097", "4098", "4101", "4104", "4105", "4191", "4213"};
// Number of entries in HISTORY_IDS.
#define HISTORY_COUNT (sizeof(HISTORY_IDS) / sizeof(HISTORY_IDS[0]))
// Most histories fetched.
#define HISTORY_MAX (HISTORY_COUNT + CHARTS_MAX)

// When the position, and the forecast, were last fetched; Unix seconds, 0 for
// never. Kept through deep sleep, like the snapshot they describe.
static RTC_DATA_ATTR int64_t s_position_time, s_forecast_time;

// The buffers an update works in, too big for the stack.
typedef struct {
    sensecap_reading_t readings[MAX_READINGS];               // the station's latest
    snapshot_tile_t tiles[MAX_TILES];                        // before ordering
    sensecap_history_point_t points[HISTORY_CACHE_MAX_POINTS]; // one history
    sensecap_history_point_t speeds[HISTORY_CACHE_MAX_POINTS]; // wind speeds, to pair with directions
} workspace_t;

// Loads the stores an update needs, the first time after a wake. Page changes
// don't need them. Takes no arguments. Returns: nothing (void).
static void prepare(void)
{
    static bool done;
    if (done) return;
    done = true;
    if (history_cache_init() != ESP_OK) ESP_LOGE(TAG, "no memory for the histories");
    records_store_init();
}

// Fetches the latest readings, retrying. creds: must not be NULL.
// readings: MAX_READINGS entries. count: receives how many were read.
// Returns: true if there was at least one.
static bool fetch_readings(const sensecap_credentials_t *creds, sensecap_reading_t *readings, size_t *count)
{
    for (int attempt = 0; attempt < ATTEMPTS; attempt++) {
        if (attempt > 0) vTaskDelay(pdMS_TO_TICKS(RETRY_MS));
        if (sensecap_client_fetch_latest_readings(creds, readings, MAX_READINGS, count) == ESP_OK) return *count > 0;
    }
    return false;
}

// Looks up the station's position and time zone if they're a day old. Keeps
// the old ones on failure. creds, s: must not be NULL. now: Unix seconds.
// Returns: nothing (void).
static void update_position(const sensecap_credentials_t *creds, snapshot_t *s, time_t now)
{
    if (s_position_time != 0 && now >= s_position_time && now - s_position_time < POSITION_MAX_AGE_S) return;
    sensecap_device_info_t info;
    if (sensecap_client_fetch_device_info(creds, &info) != ESP_OK) return;
    s->has_position = info.has_position;
    s->latitude = info.latitude;
    s->longitude = info.longitude;
    if (info.has_position) {
        long offset;
        if (air_quality_client_fetch_utc_offset_seconds(info.latitude, info.longitude, &offset) != ESP_OK) return;
        s->utc_offset_s = (int32_t)offset;
    }
    s_position_time = now;
}

// Starts a tile. tile: overwritten. id, unit: copied, cut if too long.
// value: in SenseCAP's raw unit. Returns: nothing (void).
static void set_tile(snapshot_tile_t *tile, const char *id, const char *unit, double value)
{
    memset(tile, 0, sizeof(*tile));
    strlcpy(tile->id, id, sizeof(tile->id));
    strlcpy(tile->unit, unit, sizeof(tile->unit));
    tile->value = (float)value;
}

// Builds one measurement's tile from its reading and cached history.
// reading: must not be NULL. points: scratch, HISTORY_CACHE_MAX_POINTS entries.
// tile: overwritten. Returns: false if the tile must be left out.
static bool measurement_tile(const sensecap_reading_t *reading, sensecap_history_point_t *points, snapshot_tile_t *tile)
{
    const char *id = reading->measurement_id;
    size_t count = 0;
    bool cached = history_cache_get(id, points, HISTORY_CACHE_MAX_POINTS, &count);
    set_tile(tile, id, reading->unit, reading->value);
    if (strcmp(id, "4213") == 0) {
        // SenseCAP's figure counts from the station's last reset. The app shows
        // the last 24 hours instead: the newest point of the cached totals.
        if (!cached) return false;
        tile->value = count > 0 ? (float)points[count - 1].value : 0;
        return true; // the range of a running total means nothing
    }
    double low, high, from, to;
    if (history_cache_get_range(id, &low, &high)) {
        // The newest reading can be newer than the history.
        tile->low = (float)fmin(low, reading->value);
        tile->high = (float)fmax(high, reading->value);
        tile->flags |= SNAPSHOT_TILE_HAS_RANGE;
    }
    if (cached && trend_applies(id) && trend_compute(points, count, &from, &to)) {
        tile->trend_from = (float)from;
        tile->trend_to = (float)to;
        tile->flags |= SNAPSHOT_TILE_HAS_TREND;
    }
    return true;
}

// Fills in the charts and the wind rose from the cached histories. A missing
// history leaves its chart empty. w: scratch. charts: which to fill in. now: Unix seconds. s: updated.
// Returns: nothing (void).
static void update_charts(workspace_t *w, const charts_t *charts, time_t now, snapshot_t *s)
{
    s->chart_end = now;
    s->charts = *charts;
    size_t count = 0;
    for (int i = 0; i < charts->count; i++) {
        if (!history_cache_get(CHARTS[charts->kind[i]].id, w->points, HISTORY_CACHE_MAX_POINTS, &count)) count = 0;
        snapshot_series_build(w->points, count, now, &s->series[i]);
    }
    size_t speed_count = 0;
    if (!history_cache_get("4105", w->speeds, HISTORY_CACHE_MAX_POINTS, &speed_count)) speed_count = 0;
    if (!history_cache_get("4104", w->points, HISTORY_CACHE_MAX_POINTS, &count)) count = 0;
    snapshot_arrows_build(w->points, count, w->speeds, speed_count, now, s);
    wind_rose_from_series(w->points, count, w->speeds, speed_count, &s->rose);
}

// Fetches the forecast once an hour, and drops one that has grown too old.
// now: Unix seconds. s: updated; must have a position. Returns: nothing (void).
static void update_forecast(time_t now, snapshot_t *s)
{
    char model[sizeof(s->forecast.model)];
    settings_forecast_model(model, sizeof(model));
    bool current = s_forecast_time / 3600 == now / 3600 && strcmp(model, s->forecast.model) == 0;
    if (current) return;
    if (forecast_client_fetch(s->latitude, s->longitude, now, model, &s->forecast)) {
        s_forecast_time = now;
    } else if (now - s_forecast_time > FORECAST_MAX_AGE_S) {
        memset(&s->forecast, 0, sizeof(s->forecast));
    }
}

// Fetches the alerts. If that fails, keeps the ones that haven't ended.
// now: Unix seconds. s: updated; must have a position. Returns: nothing (void).
static void update_alerts(time_t now, snapshot_t *s)
{
    nws_alerts_t *alerts = &s->alerts;
    if (nws_alerts_client_fetch(s->latitude, s->longitude, now, alerts)) return;
    uint8_t kept = 0;
    for (uint8_t i = 0; i < alerts->shown; i++) {
        if (alerts->items[i].ends == 0 || alerts->items[i].ends > now) alerts->items[kept++] = alerts->items[i];
    }
    alerts->total = (uint8_t)(alerts->total - (alerts->shown - kept));
    alerts->shown = kept;
}

// Whether a measurement's history is needed. id: must not be NULL.
// charts: the chosen charts. Returns: true if so.
static bool history_wanted(const char *id, const charts_t *charts)
{
    for (size_t i = 0; i < HISTORY_COUNT; i++) {
        if (strcmp(id, HISTORY_IDS[i]) == 0) return true;
    }
    for (int i = 0; i < charts->count; i++) {
        if (strcmp(id, CHARTS[charts->kind[i]].id) == 0) return true;
    }
    return false;
}

// Fetches everything, once online. creds, w: must not be NULL.
// indoor: whether celsius and humidity hold indoor readings. s: updated.
// Returns: true if the readings were fetched.
static bool fetch_all(const sensecap_credentials_t *creds, workspace_t *w, bool indoor, float celsius, float humidity,
                      snapshot_t *s)
{
    size_t reading_count = 0;
    if (!fetch_readings(creds, w->readings, &reading_count)) return false;
    const time_t now = time(NULL);
    update_position(creds, s, now);
    local_time_set_utc_offset_seconds(s->utc_offset_s);
    s->has_status = sensecap_client_fetch_station_status(creds, &s->status) == ESP_OK;

    // Only ask for histories the station has; the function goes by the IDs alone.
    charts_t charts;
    settings_charts(&charts);
    sensecap_reading_t wanted[HISTORY_MAX];
    size_t wanted_count = 0;
    s->reading_time = 0;
    for (size_t i = 0; i < reading_count; i++) {
        if (w->readings[i].time > s->reading_time) s->reading_time = w->readings[i].time;
        if (history_wanted(w->readings[i].measurement_id, &charts) && wanted_count < HISTORY_MAX) {
            wanted[wanted_count++] = w->readings[i];
        }
    }
    history_cache_refresh(creds, wanted, wanted_count, false, 0, 0);
    records_store_backfill_one(creds, s->utc_offset_s);
    records_store_compute(s->utc_offset_s, &s->records);
    update_charts(w, &charts, now, s);

    size_t tile_count = 0;
    for (size_t i = 0; i < reading_count; i++) {
        tile_count += measurement_tile(&w->readings[i], w->points, &w->tiles[tile_count]);
    }
    if (s->has_position) {
        air_quality_reading_t air;
        if (air_quality_client_fetch_current(s->latitude, s->longitude, &air) == ESP_OK) {
            set_tile(&w->tiles[tile_count++], TILE_ID_AIR_QUALITY, "", air.aqi);
        }
        update_alerts(now, s);
        update_forecast(now, s);
    } else {
        memset(&s->alerts, 0, sizeof(s->alerts));
        memset(&s->forecast, 0, sizeof(s->forecast));
    }
    if (indoor) {
        set_tile(&w->tiles[tile_count++], TILE_ID_INDOOR_TEMP, "\xC2\xB0" "C", celsius);
        set_tile(&w->tiles[tile_count++], TILE_ID_INDOOR_HUMIDITY, "%", humidity);
    }
    tile_count = tiles_arrange(w->tiles, tile_count, tile_order_saved_index, tile_order_is_hidden);
    tiles_store(w->tiles, tile_count, s);
    s->updated = now;
    s->magic = SNAPSHOT_MAGIC;
    return true;
}

// See update.h.
bool update_run(const sensecap_credentials_t *creds, snapshot_t *snapshot)
{
    prepare();
    float celsius = 0, humidity = 0;
#if BOARD_XIAO75
    const bool indoor = false; // this board has no sensor
#else
    bool indoor = sht4x_read(&celsius, &humidity); // before the radio warms the board
#endif
    workspace_t *w = heap_caps_calloc(1, sizeof(*w), MALLOC_CAP_SPIRAM);
    bool ok = w != NULL && wifi_connect(WIFI_TIMEOUT_MS) && wifi_sync_time() &&
              fetch_all(creds, w, indoor, celsius, humidity, snapshot);
    free(w);
    if (ok) snapshot->failures = 0;
    else if (snapshot->failures < UINT8_MAX) snapshot->failures++;
    ESP_LOGI(TAG, "%s; %u failed in a row; stack left %u", ok ? "updated" : "failed", snapshot->failures,
             (unsigned)uxTaskGetStackHighWaterMark(NULL));
    return ok;
}
