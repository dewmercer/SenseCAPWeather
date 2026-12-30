// seeed_studio/shared/weather_core/format/iso_time.c
// Purpose:
//   Implementation of format/iso_time.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "format/iso_time.h"

#include <stdio.h>
#include <string.h>

// See iso_time.h. Counts in 400-year eras with the year starting in March, so
// the leap day falls at the end.
int32_t iso_time_days(int year, int month, int day)
{
    year -= month <= 2;
    int era = (year >= 0 ? year : year - 399) / 400;
    int year_of_era = year - era * 400;
    int day_of_year = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    int day_of_era = year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
    return (int32_t)(era * 146097 + day_of_era - 719468);
}

// See iso_time.h.
bool iso_time_parse(const char *text, time_t *out_utc, int32_t *out_local_day)
{
    int year, month, day, used = 0;
    if (text == NULL || sscanf(text, "%4d-%2d-%2d%n", &year, &month, &day, &used) != 3) return false;
    if (month < 1 || month > 12 || day < 1 || day > 31) return false;
    const char *p = text + used;
    int hour = 0, minute = 0, second = 0;
    long zone_s = 0;
    if (*p == 'T') {
        if (sscanf(p, "T%2d:%2d%n", &hour, &minute, &used) != 2) return false;
        p += used;
        if (*p == ':' && sscanf(p, ":%2d%n", &second, &used) == 1) p += used;
        if (*p == '.') p += 1 + strspn(p + 1, "0123456789");
        if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 60) return false;
        if (*p == '+' || *p == '-') {
            int zone_h, zone_m;
            if (sscanf(p + 1, "%2d:%2d", &zone_h, &zone_m) != 2) return false;
            zone_s = (zone_h * 3600L + zone_m * 60L) * (*p == '-' ? -1 : 1);
        } else if (*p != 'Z' && *p != '\0') {
            return false;
        }
    } else if (*p != '\0') {
        return false;
    }
    int32_t days = iso_time_days(year, month, day);
    if (out_utc != NULL) *out_utc = (time_t)days * 86400 + hour * 3600 + minute * 60 + second - zone_s;
    if (out_local_day != NULL) *out_local_day = days;
    return true;
}

// See iso_time.h.
time_t iso_time_utc(const char *text)
{
    time_t utc = 0;
    iso_time_parse(text, &utc, NULL);
    return utc;
}
