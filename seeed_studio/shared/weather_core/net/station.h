// seeed_studio/shared/weather_core/net/station.h
// Purpose:
//   The lookups that start every update: the station's latest readings, and
//   where it is.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "net/sensecap_client.h"

// Tries at the readings, the first request of an update. It can fail just after
// joining Wi-Fi, before the network has settled.
#define STATION_ATTEMPTS 3

// Where the station is.
typedef struct {
    bool has_position; // SenseCAP has a position for it
    double latitude;   // degrees; 0 without a position
    double longitude;  // degrees; 0 without a position
    long utc_offset_s; // its local time less UTC, seconds
} station_location_t;

// Fetches the latest readings, trying up to STATION_ATTEMPTS times.
// creds: must not be NULL. pause_ms: wait between tries.
// readings/max: receives them; more than max are dropped. count: receives how many.
// Returns: ESP_OK, or the last try's error.
esp_err_t station_fetch_readings(const sensecap_credentials_t *creds, uint32_t pause_ms, sensecap_reading_t *readings,
                                 size_t max, size_t *count);

// Looks up the station's position, and from it the time zone's current offset.
// creds: must not be NULL. location: what's known so far; updated as far as the
// lookups succeed, and the offset only if there's a position.
// Returns: true if there's nothing left to look up; false to try again next time.
bool station_look_up_location(const sensecap_credentials_t *creds, station_location_t *location);
