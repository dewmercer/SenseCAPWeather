// seeed_studio/shared/epaper_app/model/schedule.h
// Purpose:
//   When to fetch, redraw and sleep, on battery and on USB.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

// Pure rules, so host_tests/ can check them.

// Seconds between fetches on USB: SenseCAP's own update interval.
#define SCHEDULE_USB_FETCH_S (5 * 60)
// How early an automatic redraw on USB may come, seconds. Half a fetch, so it
// lands on whichever fetch is nearest the interval.
#define SCHEDULE_USB_DRAW_EARLY_S (SCHEDULE_USB_FETCH_S / 2)
// Minutes between refreshes by day on battery until the user chooses. One of SCHEDULE_REFRESH_MIN.
#define SCHEDULE_BATTERY_DEFAULT_MIN 30
// The same on USB, where power isn't scarce. One of SCHEDULE_REFRESH_MIN.
#define SCHEDULE_USB_DEFAULT_MIN 10
// Shortest time between refreshes at night, seconds.
#define SCHEDULE_NIGHT_S (60 * 60)
// Sleep after a fault on battery, seconds.
#define SCHEDULE_FAULT_SLEEP_S (30 * 60)
// Number of refresh intervals on offer.
#define SCHEDULE_REFRESH_COUNT 7
// Local hour the night interval starts, 0-23.
#define SCHEDULE_NIGHT_START_HOUR 22
// Local hour the night interval ends, 0-23.
#define SCHEDULE_NIGHT_END_HOUR 6
// Longest a picture may stay up without a redraw, seconds (image retention).
#define SCHEDULE_FORCED_DRAW_S (24 * 60 * 60)
// Failed fetches in a row before the "no connection" notice.
#define SCHEDULE_FAILURES_BEFORE_NOTICE 3
// Battery level, percent, below which the device stops waking itself.
#define SCHEDULE_BATTERY_EMPTY_PERCENT 5

// The refresh intervals on offer, in minutes, shortest first.
extern const uint16_t SCHEDULE_REFRESH_MIN[SCHEDULE_REFRESH_COUNT];

// How often the user wants the screen refreshed by day, in minutes; each is one
// of SCHEDULE_REFRESH_MIN.
typedef struct {
    uint16_t battery; // also how often the device wakes to fetch
    uint16_t usb;
} refresh_t;

// Whether an interval is on offer. minutes: any number. Returns: true if so.
bool schedule_refresh_valid(long minutes);

// Seconds between screen refreshes: the user's choice by day, and at least
// SCHEDULE_NIGHT_S at night.
// refresh: the choice. usb: on USB power. now: Unix seconds.
// utc_offset_s: seconds east of UTC. Returns: the interval.
long schedule_refresh_interval_s(const refresh_t *refresh, bool usb, time_t now, long utc_offset_s);

// Seconds between fetches: the refresh interval on battery, SCHEDULE_USB_FETCH_S on USB.
// Arguments: as above. Returns: the interval.
long schedule_fetch_interval_s(const refresh_t *refresh, bool usb, time_t now, long utc_offset_s);

// Seconds until the next fetch.
// refresh, usb, now, utc_offset_s: as above. last_fetch: when the last attempt was
// made, successful or not; 0 for never.
// Returns: 0 if due now, else up to the interval. A clock that went
// backwards counts as due.
long schedule_seconds_to_fetch(const refresh_t *refresh, bool usb, time_t now, long utc_offset_s, time_t last_fetch);

// Whether to redraw after an automatic update (button presses always redraw).
// On battery that's whenever the picture changed. On USB, which fetches more
// often, it's no more often than the refresh interval unless there's a new
// alert, as each redraw flashes for half a minute.
// refresh: as above. usb: on USB power. changed: the new picture differs from the one showing.
// new_alert: it shows an alert the last one didn't.
// now, last_draw: Unix seconds; last_draw 0 for never. utc_offset_s: as above.
// Returns: true to redraw.
bool schedule_should_draw(const refresh_t *refresh, bool usb, bool changed, bool new_alert, time_t now, long utc_offset_s,
                          time_t last_draw);

// Whether to redraw after a failed update. The last picture stays up until
// SCHEDULE_FAILURES_BEFORE_NOTICE failures, then changes once.
// failures: in a row, this one included. notice_drawn: the notice is showing.
// now, last_draw: as above.
// Returns: true to redraw.
bool schedule_should_draw_failure(int failures, bool notice_drawn, time_t now, time_t last_draw);

// Whether the battery is too low to keep waking.
// usb: on USB power (never too low then). percent: 0-100, or -1 if unknown.
// Returns: true to show the charge notice and sleep until a button press.
bool schedule_battery_empty(bool usb, int percent);
