// seeed_studio/indicator/main/format/local_time.h
// Purpose:
//   Interface for the station's UTC offset and the local wall-clock time shown on screen.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <time.h>

// In-memory cache of the station's UTC offset, used to show the
// device's own local wall-clock time (ui/dashboard_tileview.c's corner
// clock, ui/idle_screen.c) without changing the process's own timezone —
// requested directly: "The time and date are currently being displayed
// in UTC. Change it to be displayed in devices current time zone."
//
// The process TZ stays pinned to "UTC0" (set once in app_main.c) for the
// whole life of the program — net/http_time.c's ISO-8601/Open-Meteo
// timestamp parsing goes through mktime() under that assumption, and
// every reading's timestamp, every history fetch's time_start/time_end
// window, and app_main.c's own NTP-sync log line all depend on it never
// changing. Rather than touch that global setting (and risk silently
// corrupting all of the above), display code that wants local time
// instead adds this file's cached offset to time(NULL) itself (see
// local_time_now()) and formats the result the same way it always
// formatted UTC — the process's notion of "now" is never altered, only
// what gets shown on screen.
//
// The offset itself comes from net/air_quality_client.h's
// air_quality_client_fetch_utc_offset_seconds(), a lookup by the station's
// own registered SenseCAP position that app_main.c's update_location()
// repeats every hour, so the display follows daylight saving time within
// about an hour of it starting or ending.

// Sets the UTC offset (seconds east of UTC; negative for west) that
// local_time_now() adds to time(NULL). Called after each successful lookup.
// offset_seconds: any long; a real timezone's offset is typically in
// [-12*3600, +14*3600], but this function doesn't validate the range —
// whatever the caller passes is used as-is.
// Returns: nothing (void).
void local_time_set_utc_offset_seconds(long offset_seconds);

// Returns the station's local wall-clock time as a time_t whose
// broken-down representation (via gmtime_r()/localtime_r() — both behave
// identically in this process, since its own TZ is pinned to "UTC0", so
// either just decomposes the given time_t with no further shift of its
// own) reflects the device's own timezone, not UTC.
// Takes no arguments.
// Returns: time(NULL) plus the currently-set UTC offset (0/UTC until
// local_time_set_utc_offset_seconds() is ever called). This is NOT a
// real Unix timestamp once the offset is non-zero — real timestamps are
// always UTC-based. Only use this for formatting a value for display
// (feed it straight to gmtime_r()/localtime_r() then strftime()); never
// use it for anything that needs a real, comparable Unix timestamp (history
// chart time-window math, reading age comparisons, etc.) — call
// time(NULL) directly for that, same as every other file in this app
// already does.
time_t local_time_now(void);

// The UTC offset local_time_set_utc_offset_seconds() last set, seconds
// east of UTC (0 until it's called) — for code that needs local *day
// boundaries* as real Unix timestamps (format/astronomy.c's rise/set
// search, storage/records_store.c's per-day summaries): local midnight
// is a real timestamp minus this offset.
// Takes no arguments.
// Returns: the cached offset, any long.
long local_time_utc_offset_seconds(void);
