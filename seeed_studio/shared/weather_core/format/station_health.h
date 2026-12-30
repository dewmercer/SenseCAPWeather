// seeed_studio/shared/weather_core/format/station_health.h
// Purpose:
//   Interface for the dashboard's station warning banner text.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

// Decides the dashboard's station warnings — "no new readings since …",
// "station offline", "battery low" — and formats them as one banner text.
// A port of StationStatus.swift's StationHealth. Pure function — safe from
// any task.

#include <stdbool.h>
#include <stddef.h>
#include <time.h>
#include "net/sensecap_client.h"

// Smallest staleness threshold, in seconds: 30 minutes (six missed reports
// at the usual 5-minute interval).
#define STATION_HEALTH_MIN_STALE_SECONDS (30 * 60)

// How many report intervals a reading may be overdue before it's stale,
// for a station that reports less often than every 10 minutes.
#define STATION_HEALTH_STALE_REPORT_INTERVALS 3

// What to put before each kind of warning: characters of the caller's font,
// or "" for none. Never NULL.
typedef struct {
    const char *warning; // before "no new readings" and "station offline"
    const char *battery; // before "battery low"
} station_health_icons_t;

// Builds the warning banner text.
// out: caller-owned buffer for the NUL-terminated text ("" when there's
// nothing to warn about); must not be NULL.
// out_size: capacity of `out`; 128 is plenty.
// latest_utc: epoch time of the newest reading, or 0 if there are none
// (no staleness check then).
// status: the station's SenseCAP status, or NULL if that fetch hasn't
// succeeded (no offline/battery warnings then).
// now_utc: the current epoch time; values before 2020 (clock not yet set
// by SNTP) skip the staleness check.
// local_offset_seconds: added to latest_utc to show the "since" time in
// local time (see format/local_time.h).
// icons: what to put before each warning, or NULL for nothing.
// Returns: the number of warnings in the text (0–2): staleness or offline
// (never both — offline only shows while readings are fresh), plus
// battery low. Each warning is on its own line.
size_t station_health_format(char *out, size_t out_size, time_t latest_utc, const sensecap_station_status_t *status,
                             time_t now_utc, long local_offset_seconds, const station_health_icons_t *icons);
