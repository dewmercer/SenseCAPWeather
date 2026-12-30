// seeed_studio/shared/weather_core/format/station_health.c
// Purpose:
//   Implementation of format/station_health.h: stale, offline and low-battery warnings.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "format/station_health.h"

#include <stdio.h>
#include <string.h>

#include "format/i18n.h"

// Epoch time of 2020-01-01T00:00:00Z — any clock reading before it means
// SNTP hasn't set the time yet, so "how old is this reading" is meaningless.
#define CLOCK_VALID_AFTER ((time_t)1577836800)

// Appends one warning to the banner text, on a line of its own.
// out, out_size: the banner buffer and its capacity; must not be NULL.
// icon: goes before the warning, with a space; "" for none.
// line: the NUL-terminated warning; must not be NULL.
// Returns: nothing (void). Text that doesn't fit is truncated.
static void append_line(char *out, size_t out_size, const char *icon, const char *line)
{
    size_t used = strlen(out);
    if (used >= out_size - 1) {
        return;
    }
    snprintf(out + used, out_size - used, "%s%s%s%s", used > 0 ? "\n" : "", icon, icon[0] != '\0' ? " " : "", line);
}

// See station_health.h for this function's full contract.
size_t station_health_format(char *out, size_t out_size, time_t latest_utc, const sensecap_station_status_t *status,
                             time_t now_utc, long local_offset_seconds, const station_health_icons_t *icons)
{
    static const station_health_icons_t NO_ICONS = {"", ""};
    if (icons == NULL) icons = &NO_ICONS;
    out[0] = '\0';
    size_t count = 0;
    char line[96];

    long threshold = STATION_HEALTH_MIN_STALE_SECONDS;
    if (status != NULL && status->report_interval_minutes > 0) {
        long by_interval = (long)STATION_HEALTH_STALE_REPORT_INTERVALS * status->report_interval_minutes * 60;
        if (by_interval > threshold) threshold = by_interval;
    }

    bool stale = latest_utc > 0 && now_utc >= CLOCK_VALID_AFTER && difftime(now_utc, latest_utc) > threshold;
    if (stale) {
        time_t latest_local = latest_utc + local_offset_seconds;
        time_t now_local = now_utc + local_offset_seconds;
        struct tm latest_tm;
        struct tm now_tm;
        gmtime_r(&latest_local, &latest_tm);
        gmtime_r(&now_local, &now_tm);
        char when[24];
        bool same_day = latest_tm.tm_year == now_tm.tm_year && latest_tm.tm_yday == now_tm.tm_yday;
        char pattern[16]; // the time alone, or the language's short date then the time
        snprintf(pattern, sizeof(pattern), "%s%s", same_day ? "" : i18n_numeric_date_format(false),
                 same_day ? "%H:%M" : " %H:%M");
        strftime(when, sizeof(when), pattern, &latest_tm);
        snprintf(line, sizeof(line), tr("No new readings since %s"), when);
        append_line(out, out_size, icons->warning, line);
        count++;
    } else if (status != NULL && !status->online) {
        append_line(out, out_size, icons->warning, tr("SenseCAP reports the station offline"));
        count++;
    }

    if (status != NULL && status->battery_low) {
        if (status->battery_percent >= 0) {
            snprintf(line, sizeof(line), tr("Station battery low (%d%%)"), status->battery_percent);
        } else {
            snprintf(line, sizeof(line), "%s", tr("Station battery low"));
        }
        append_line(out, out_size, icons->battery, line);
        count++;
    }
    return count;
}
