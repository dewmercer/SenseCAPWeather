// seeed_studio/shared/weather_core/net/station.h
// Purpose:
//   What every display does first at each refresh: get the station's latest
//   readings, and now and then its position and time zone.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "net/sensecap_client.h"

// Where the station is.
typedef struct {
    bool has_position; // whether SenseCAP has a position for it
    double latitude;   // degrees, -90 to 90; only if has_position
    double longitude;  // degrees, -180 to 180; only if has_position
    long utc_offset_s; // local time less UTC, seconds; 0 until it's known
} station_location_t;

// Gets the latest readings, trying up to three times: just after joining Wi-Fi
// the first request can fail. Blocks.
// creds, readings, max_readings, count: as for sensecap_client_fetch_latest_readings().
// retry_ms: pause between tries, ms.
// Returns: ESP_OK, or the last try's error.
esp_err_t station_fetch_readings(const sensecap_credentials_t *creds, sensecap_reading_t *readings,
                                 size_t max_readings, size_t *count, uint32_t retry_ms);

// Looks up where the station is and its offset from UTC, which changes with
// daylight saving time. Blocks for up to two requests.
// creds: the station's. location: updated with whatever was found; the rest is
// left as it was. Neither may be NULL.
// Returns: true if there's nothing more to find for now; false to try again
// at the next refresh.
bool station_update_location(const sensecap_credentials_t *creds, station_location_t *location);
