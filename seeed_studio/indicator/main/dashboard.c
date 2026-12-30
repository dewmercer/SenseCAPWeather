// seeed_studio/indicator/main/dashboard.c
// Purpose:
//   Implementation of dashboard.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "dashboard.h"

#include <stdatomic.h>
#include <string.h>

#include "board/display_init.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "format/local_time.h"
#include "format/rain_accumulation.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/timers.h"
#include "lvgl.h"
#include "net/air_quality_client.h"
#include "net/history_cache.h"
#include "net/retry.h"
#include "net/station.h"
#include "sensor/onboard_sensor_history.h"
#include "storage/records_store.h"
#include "ui/dashboard_tileview.h"
#include "ui/idle_screen.h"
#include "ui/station_cards.h"
#include "web.h"

// ESP_LOG tag for this file.
static const char *TAG = "dashboard";

// Interval, in milliseconds, between automatic dashboard refreshes.
// Meaning/range: SenseCAP only refreshes "latest telemetry" every ~5
// minutes — matches the cadence DashboardView.swift's autoRefreshTimer
// and the Apache backend's own cache both use (see root CLAUDE.md's
// "Architecture"). Fixed at 5 * 60 * 1000 = 300000 (5 minutes); not
// user-configurable.
#define REFRESH_INTERVAL_MS (5 * 60 * 1000)

// Capacity, in elements, of refresh()'s fixed-size readings array.
// Meaning/range: an upper bound on how many distinct measurement_ids one
// SenseCAP device can report; readings beyond this count are silently
// dropped by sensecap_client_fetch_latest_readings() (matching this
// device's fixed, small-RAM budget) rather than treated as an error. A
// real device reports well under 32 channels in practice.
#define MAX_READINGS 32

// This device's SenseCAP credentials. Set by dashboard_start(), before anything
// here uses them.
static sensecap_credentials_t s_credentials;
// Where the station is, as far as SenseCAP has told. Without a position there's
// no Air Quality tile. Used only by the refresh task.
static station_location_t s_location;

// How often the station's position and UTC offset are looked up again,
// seconds: daylight saving time starts and ends, and a position may be added
// or changed. Until a lookup succeeds, every refresh tries. Fixed at 1 hour.
#define LOCATION_INTERVAL_S 3600

// Delay between tries at the latest readings, ms. The first refresh can land
// before the network has settled, and without another try the dashboard would
// stay blank, as if frozen, until the next refresh. Fixed at 5 seconds.
#define REFRESH_RETRY_DELAY_MS 5000

// Maximum raw Rain Accumulation history points
// substitute_rain_rolling_total() fetches to compute the tile's figure
// from. Meaning/range: 288 is 24 hours at SenseCAP's ~5-minute reporting
// cadence — the same cap net/sensecap_client.c's own HISTORY_LIMIT
// applies to a 24-hour fetch, so this never truncates a response that
// call would return in full. Fixed; not user-configurable.
#define RAIN_HISTORY_MAX_POINTS 288

// Replaces the Rain Accumulation reading's raw value with a rolling
// 24-hour total, in place, before the tiles are drawn — or drops the
// reading entirely if that can't be computed this cycle.
//
// SenseCAP reports "4213" as a running total *since the station was last
// reset* (weeks or months, potentially), which says less and less about
// "how much has it actually rained" the longer the station runs. Every
// other platform target substitutes a computed rolling 24-hour total for
// it before display (see format/rain_accumulation.h, and e.g.
// ios/SenseCAP_Weather/Networking/SenseCAPClient.swift's
// fetchLatestReadings()); this is that same substitution, and it is what
// makes the tile agree with the trailing-total history chart behind it
// (net/history_cache.c) — both are "rain in the last 24 hours".
//
// Costs one extra list_telemetry_data request per refresh cycle, on the
// same background task as the readings fetch itself. On failure the
// reading is removed from the array rather than left showing SenseCAP's
// misleading raw figure — the same degrade-by-omission choice the other
// platforms make (the tile simply doesn't appear that cycle).
//
// readings: the refresh's readings array, modified in place; must not be
// NULL if *reading_count > 0.
// reading_count: in/out — the number of valid entries in `readings`,
// decremented by one if the Rain Accumulation reading is dropped; must
// not be NULL.
// Returns: nothing (void). A missing "4213" reading (this station doesn't
// report rain) is a no-op, not an error.
static void substitute_rain_rolling_total(sensecap_reading_t *readings, size_t *reading_count)
{
    size_t index = *reading_count;
    for (size_t i = 0; i < *reading_count; i++) {
        if (strcmp(readings[i].measurement_id, RAIN_ACCUMULATION_MEASUREMENT_ID) == 0) {
            index = i;
            break;
        }
    }
    if (index == *reading_count) {
        return;
    }

    // static (not stack-local) for the same reason `readings` itself is —
    // see refresh()'s comment; only ever touched on that one task.
    static sensecap_history_point_t history[RAIN_HISTORY_MAX_POINTS];
    size_t count = 0;
    esp_err_t err =
        sensecap_client_fetch_history(&s_credentials, RAIN_ACCUMULATION_MEASUREMENT_ID, history,
                                      RAIN_HISTORY_MAX_POINTS, &count, 0);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "refresh: rain history fetch failed (%s), omitting the rain tile this cycle",
                 esp_err_to_name(err));
        memmove(&readings[index], &readings[index + 1],
                (*reading_count - index - 1) * sizeof(sensecap_reading_t));
        (*reading_count)--;
        return;
    }
    readings[index].value = rain_rolling_total(history, count);
}

// Snapshots everything the station cards (ui/station_cards.h) draw from:
// the position, the latest temperature/humidity/wind, the 24-hour
// temperature range and wind readings from net/history_cache.h, and the
// records from storage/records_store.h. Runs on the refresh task, after
// history_cache_refresh(), and touches no LVGL object.
// readings/reading_count: this cycle's readings (count may be 0).
// out: filled in; must not be NULL.
// Returns: nothing (void).
static void build_station_cards(const sensecap_reading_t *readings, size_t reading_count, station_cards_data_t *out)
{
    memset(out, 0, sizeof(*out));
    out->has_position = s_location.has_position;
    out->latitude = s_location.latitude;
    out->longitude = s_location.longitude;
    out->utc_offset_s = local_time_utc_offset_seconds();
    for (size_t i = 0; i < reading_count; i++) {
        const sensecap_reading_t *r = &readings[i];
        if (strcmp(r->measurement_id, "4097") == 0) { out->has_air = true; out->air_c = r->value; }
        else if (strcmp(r->measurement_id, "4098") == 0) { out->has_humidity = true; out->humidity = r->value; }
        else if (strcmp(r->measurement_id, "4105") == 0) { out->has_wind = true; out->wind_mps = r->value; }
    }
    out->has_temp_range = history_cache_get_range("4097", &out->temp_min_c, &out->temp_max_c);
    records_store_compute(out->utc_offset_s, &out->records);
    // static: 2 × 300 points × 16 bytes is too much for this task's stack.
    static sensecap_history_point_t directions[HISTORY_CACHE_MAX_POINTS], speeds[HISTORY_CACHE_MAX_POINTS];
    size_t direction_count = 0, speed_count = 0;
    if (history_cache_get("4104", directions, HISTORY_CACHE_MAX_POINTS, &direction_count)
        && history_cache_get("4105", speeds, HISTORY_CACHE_MAX_POINTS, &speed_count)) {
        wind_rose_from_series(directions, direction_count, speeds, speed_count, &out->rose);
    } else {
        wind_rose_init(&out->rose);
    }
}

// Whether a refresh is running, so that a slow one (a poor connection can
// take minutes) is never joined by a second using the same static buffers
// and, together, too much memory. Set by start_refresh(), cleared by
// refresh_task().
static atomic_bool s_refreshing = false;

// Looks up the station's position and local UTC offset, if that's due (see
// LOCATION_INTERVAL_S). On failure, keeps what's known and tries again next
// refresh. Without an offset, times show as UTC.
// Takes no arguments (updates s_location and format/local_time.h's offset).
// Returns: nothing (void).
static void update_location(void)
{
    // When the last complete lookup was, seconds since start, or RETRY_NEVER.
    static int64_t checked_at = RETRY_NEVER;
    const int64_t now = esp_timer_get_time() / 1000000;
    if (!retry_due(checked_at, now, LOCATION_INTERVAL_S)) return;
    if (!station_look_up_location(&s_credentials, &s_location)) return;
    local_time_set_utc_offset_seconds(s_location.utc_offset_s);
    checked_at = now;
}

// Fetches latest readings + Air Quality (if a position is on file) and
// pushes them into the dashboard tileview, then (see the
// history_cache_refresh() call below) re-fetches every one of those
// measurement_ids' 24h history into net/history_cache.h's background
// cache — the same "continuously fetched" cadence as the tiles
// themselves, requested directly: "Change the code so that history data
// is continuously fetched in the same way the tiles update. Tapping on
// a tile should display the latest fetched data without doing a new
// fetch." Every chart's data is therefore already in the cache, so
// ui/history_chart.c's history_chart_show() never blocks on the network.
//
// Runs on its own task (network calls block), so the actual LVGL update
// is wrapped in display_lvgl_lock()/unlock() — required for *any* LVGL
// call made outside lvgl_task (see display_init.h's doc comment on why —
// this app's original boot-crash history is exactly what skipping this
// looks like). The history_cache_refresh() call below touches no LVGL object
// at all (net/history_cache.h's cache is guarded by its own separate
// mutex), so it deliberately runs *outside* the
// display_lvgl_lock()/unlock() pair — there's no reason to hold the UI
// lock for the many-seconds-long sequence of per-measurement HTTP
// fetches that call performs.
// Takes no arguments (reads s_credentials and the position directly).
// Returns: nothing (void) — a failed fetch is logged, and the dashboard
// keeps what it shows until the next refresh.
static void refresh(void)
{
    // Fixed-capacity scratch buffer for this refresh's readings — static
    // (not stack-local) purely to avoid putting a
    // MAX_READINGS * sizeof(sensecap_reading_t)-sized array on this
    // task's stack; only ever accessed from within this function, on
    // this task, so there's no cross-task-safety concern despite being
    // static.
    static sensecap_reading_t readings[MAX_READINGS];
    size_t reading_count = 0;
    if (station_fetch_readings(&s_credentials, REFRESH_RETRY_DELAY_MS, readings, MAX_READINGS, &reading_count) != ESP_OK) {
        return;
    }

    update_location(); // before anything that needs the position or local time

    air_quality_reading_t air_quality = {0};
    bool have_air_quality = false;
    if (s_location.has_position) {
        have_air_quality = air_quality_client_fetch_current(s_location.latitude, s_location.longitude,
                                                            &air_quality) == ESP_OK;
    }

    // Before anything is drawn: "4213" arrives as a since-last-reset
    // running total, which isn't what this app displays for it.
    substitute_rain_rolling_total(readings, &reading_count);

    // The station's own health (online/battery) for the dashboard's warning
    // banner — optional: on failure the banner just keeps the last status
    // (the "no new readings" check needs only the readings).
    sensecap_station_status_t station_status;
    bool have_station_status = sensecap_client_fetch_station_status(&s_credentials, &station_status) == ESP_OK;

    display_lvgl_lock();
    dashboard_tileview_update(readings, reading_count, &air_quality, have_air_quality);
    if (have_station_status) {
        dashboard_tileview_set_station_status(&station_status);
    }
    display_lvgl_unlock();
    ESP_LOGI(TAG, "refresh: updated %u tile(s)%s", (unsigned)reading_count, have_air_quality ? " + air quality" : "");

    history_cache_refresh(&s_credentials, readings, reading_count, s_location.has_position, s_location.latitude,
                          s_location.longitude);

    // One missing past day per cycle into the Records store (three
    // requests), then the station cards from the now-fresh history.
    records_store_backfill_one(&s_credentials, local_time_utc_offset_seconds());
    static station_cards_data_t cards;
    build_station_cards(readings, reading_count, &cards);

    // The tiles were rebuilt above from the *previous* cycle's history;
    // now that it's fresh, bring their 24-hour low/high lines up to date.
    display_lvgl_lock();
    dashboard_tileview_set_cards(&cards);
    dashboard_tileview_refresh_extremes();
    display_lvgl_unlock();
}

// FreeRTOS task entry point: runs one refresh(), then lets the next start.
// arg: unused. Returns: nothing — it deletes its own task.
static void refresh_task(void *arg)
{
    (void)arg;
    refresh();
    atomic_store(&s_refreshing, false);
    vTaskDelete(NULL);
}

// Starts refresh_task() on a new FreeRTOS task, so callers (the boot
// sequence, and refresh_timer_cb() below) never block on the fetch
// itself. Does nothing if the last refresh is still running.
// Takes no arguments.
// Returns: nothing (void) — the refresh's result is applied to the
// dashboard asynchronously; this function only starts the task.
static void start_refresh(void)
{
    if (atomic_exchange(&s_refreshing, true)) {
        ESP_LOGW(TAG, "refresh: the last one is still running, skipping this one");
        return;
    }
    if (xTaskCreate(refresh_task, "refresh", 8192, NULL, tskIDLE_PRIORITY + 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "refresh: not enough memory to start");
        atomic_store(&s_refreshing, false); // the next timer tick tries again
    }
}

// FreeRTOS software-timer callback fired every REFRESH_INTERVAL_MS —
// triggers one dashboard refresh, and (see
// onboard_sensor_history_sample()'s own doc comment for why this shares
// the same timer rather than running its own) one onboard-sensor-history
// sample. Runs on the timer service task, not lvgl_task — safe to call
// onboard_sensor_history_sample() directly here with no
// display_lvgl_lock()/unlock(), since it touches no LVGL object, only
// sensor/onboard_sensor_history.h's own separately-mutex-guarded
// storage.
// timer: the TimerHandle_t that fired; unused (this app only has one
// such timer, so there's nothing to distinguish).
// Returns: nothing (void) — matches TimerCallbackFunction_t's signature.
static void refresh_timer_cb(TimerHandle_t timer)
{
    (void)timer;
    start_refresh();
    onboard_sensor_history_sample();
}

// FreeRTOS task entry point: creates+loads the dashboard, and starts the
// first refresh, the 5-minute refresh cycle and the web settings page. See dashboard_start().
// arg: unused. Returns: nothing — it deletes its own task.
static void start_dashboard_task(void *arg)
{
    (void)arg;
    display_lvgl_lock();
    lv_scr_load(dashboard_tileview_create());
    // Must come after the dashboard is created and loaded, not before —
    // see idle_screen_init()'s own doc comment for why (it captures
    // lv_scr_act() as "the screen to restore" once the user goes idle,
    // which would be wrong if called any earlier).
    idle_screen_init();
    display_lvgl_unlock();
    ESP_LOGI(TAG, "dashboard started");

    start_refresh();
    // Seeds the first onboard-sensor-history point immediately, rather
    // than leaving every onboard-sensor chart empty for a full
    // REFRESH_INTERVAL_MS until refresh_timer_cb()'s first tick — mirrors
    // start_refresh()'s own "kick off the first fetch now, not on a
    // delay" role for the SenseCAP-driven tiles/charts, immediately
    // above.
    onboard_sensor_history_sample();

    // Never stopped or deleted, so its handle isn't kept.
    TimerHandle_t timer = xTimerCreate("refresh_timer", pdMS_TO_TICKS(REFRESH_INTERVAL_MS), pdTRUE, NULL, refresh_timer_cb);
    if (timer == NULL || xTimerStart(timer, portMAX_DELAY) != pdPASS) {
        ESP_LOGE(TAG, "can't start the refresh timer — restarting");
        esp_restart(); // the dashboard would never update again
    }
    web_start(); // now that there's a dashboard for its changes to redraw
    vTaskDelete(NULL);
}

// See dashboard.h. The work runs on its own task, as building every tile needs
// more stack than app_main()'s.
void dashboard_start(const sensecap_credentials_t *credentials)
{
    s_credentials = *credentials;
    if (xTaskCreate(start_dashboard_task, "start_dashboard", 8192, NULL, tskIDLE_PRIORITY + 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "not enough memory to start the dashboard — restarting");
        esp_restart();
    }
}
