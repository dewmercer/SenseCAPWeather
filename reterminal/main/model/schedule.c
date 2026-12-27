// reterminal/main/model/schedule.c
// Purpose:
//   Implementation of model/schedule.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "model/schedule.h"

// See schedule.h.
long schedule_fetch_interval_s(bool usb, time_t now, long utc_offset_s)
{
    if (usb) return SCHEDULE_USB_FETCH_S;
    int hour = (int)((((long long)now + utc_offset_s) % 86400 + 86400) % 86400 / 3600);
    bool night = hour >= SCHEDULE_NIGHT_START_HOUR || hour < SCHEDULE_NIGHT_END_HOUR;
    return night ? SCHEDULE_BATTERY_NIGHT_S : SCHEDULE_BATTERY_DAY_S;
}

// See schedule.h.
long schedule_seconds_to_fetch(bool usb, time_t now, long utc_offset_s, time_t last_fetch)
{
    if (last_fetch == 0 || now < last_fetch) return 0;
    long long left = (long long)last_fetch + schedule_fetch_interval_s(usb, now, utc_offset_s) - now;
    return left > 0 ? (long)left : 0;
}

// See schedule.h.
bool schedule_should_draw(bool usb, bool changed, bool new_alert, time_t now, long utc_offset_s, time_t last_draw)
{
    if (last_draw == 0 || now < last_draw || now - last_draw >= SCHEDULE_FORCED_DRAW_S) return true;
    if (!changed) return false;
    long interval = schedule_fetch_interval_s(false, now, utc_offset_s) - SCHEDULE_USB_DRAW_EARLY_S;
    return !usb || new_alert || now - last_draw >= interval;
}

// See schedule.h.
bool schedule_should_draw_failure(int failures, bool notice_drawn, time_t now, time_t last_draw)
{
    if (failures >= SCHEDULE_FAILURES_BEFORE_NOTICE && !notice_drawn) return true;
    return schedule_should_draw(false, false, false, now, 0, last_draw);
}

// See schedule.h.
bool schedule_battery_empty(bool usb, int percent)
{
    return !usb && percent >= 0 && percent < SCHEDULE_BATTERY_EMPTY_PERCENT;
}
