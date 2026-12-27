// reterminal/main/model/schedule.h
// Purpose:
//   When to fetch, redraw and sleep, on battery and on USB.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <time.h>

// Pure rules, so host_tests/ can check them.

// Seconds between fetches on USB: SenseCAP's own update interval.
#define SCHEDULE_USB_FETCH_S (5 * 60)
// Shortest time between automatic redraws on USB, seconds.
#define SCHEDULE_USB_DRAW_S (15 * 60)
// Seconds between fetches on battery by day.
#define SCHEDULE_BATTERY_DAY_S (30 * 60)
// Seconds between fetches on battery at night.
#define SCHEDULE_BATTERY_NIGHT_S (60 * 60)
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

// Seconds between fetches.
// usb: on USB power. now: Unix seconds. utc_offset_s: seconds east of UTC.
// Returns: one of the intervals above.
long schedule_fetch_interval_s(bool usb, time_t now, long utc_offset_s);

// Seconds until the next fetch.
// usb, now, utc_offset_s: as above. last_fetch: when the last attempt was
// made, successful or not; 0 for never.
// Returns: 0 if due now, else up to the interval. A clock that went
// backwards counts as due.
long schedule_seconds_to_fetch(bool usb, time_t now, long utc_offset_s, time_t last_fetch);

// Whether to redraw after an automatic update (button presses always redraw).
// usb: on USB power. changed: the new picture differs from the one showing.
// now, last_draw: Unix seconds; last_draw 0 for never.
// Returns: true to redraw.
bool schedule_should_draw(bool usb, bool changed, time_t now, time_t last_draw);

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
