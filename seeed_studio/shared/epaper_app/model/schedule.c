// seeed_studio/shared/epaper_app/model/schedule.c
// Purpose:
//   Implementation of model/schedule.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "model/schedule.h"

// See schedule.h.
const uint16_t SCHEDULE_REFRESH_MIN[SCHEDULE_REFRESH_COUNT] = {5, 10, 15, 30, 60, 120, 240};

// Whether a picture has been up long enough to be redrawn whatever it shows.
// now, last_draw: Unix seconds; last_draw 0 for never. Returns: true if so.
static bool draw_overdue(time_t now, time_t last_draw)
{
    return last_draw == 0 || now < last_draw || now - last_draw >= SCHEDULE_FORCED_DRAW_S;
}

// See schedule.h.
bool schedule_refresh_valid(long minutes)
{
    for (int i = 0; i < SCHEDULE_REFRESH_COUNT; i++) {
        if (minutes == SCHEDULE_REFRESH_MIN[i]) return true;
    }
    return false;
}

// See schedule.h.
long schedule_refresh_interval_s(const refresh_t *refresh, bool usb, time_t now, long utc_offset_s)
{
    const long day = 60L * (usb ? refresh->usb : refresh->battery);
    int hour = (int)((((long long)now + utc_offset_s) % 86400 + 86400) % 86400 / 3600);
    bool night = hour >= SCHEDULE_NIGHT_START_HOUR || hour < SCHEDULE_NIGHT_END_HOUR;
    return night && day < SCHEDULE_NIGHT_S ? SCHEDULE_NIGHT_S : day;
}

// See schedule.h.
long schedule_fetch_interval_s(const refresh_t *refresh, bool usb, time_t now, long utc_offset_s)
{
    return usb ? SCHEDULE_USB_FETCH_S : schedule_refresh_interval_s(refresh, false, now, utc_offset_s);
}

// See schedule.h.
long schedule_seconds_to_fetch(const refresh_t *refresh, bool usb, time_t now, long utc_offset_s, time_t last_fetch)
{
    if (last_fetch == 0 || now < last_fetch) return 0;
    long long left = (long long)last_fetch + schedule_fetch_interval_s(refresh, usb, now, utc_offset_s) - now;
    return left > 0 ? (long)left : 0;
}

// See schedule.h.
bool schedule_should_draw(const refresh_t *refresh, bool usb, bool changed, bool new_alert, time_t now, long utc_offset_s,
                          time_t last_draw)
{
    if (draw_overdue(now, last_draw)) return true;
    if (!changed) return false;
    long interval = schedule_refresh_interval_s(refresh, true, now, utc_offset_s) - SCHEDULE_USB_DRAW_EARLY_S;
    return !usb || new_alert || now - last_draw >= interval;
}

// See schedule.h.
bool schedule_should_draw_failure(int failures, bool notice_drawn, time_t now, time_t last_draw)
{
    if (failures >= SCHEDULE_FAILURES_BEFORE_NOTICE && !notice_drawn) return true;
    return draw_overdue(now, last_draw);
}

// See schedule.h.
bool schedule_battery_empty(bool usb, int percent)
{
    return !usb && percent >= 0 && percent < SCHEDULE_BATTERY_EMPTY_PERCENT;
}
