// seeed_studio/shared/epaper_app/format/forecast.c
// Purpose:
//   Implementation of format/forecast.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "format/forecast.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "format/iso_time.h"

// Compass points clockwise from north, 22.5 degrees apart.
static const char *const COMPASS[16] = {"N", "NNE", "NE", "ENE", "E", "ESE", "SE", "SSE",
                                        "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW"};

// Whether text contains any of the words.
// text: lower-case text. words: NULL-terminated list. Returns: true on a match.
static bool contains_any(const char *text, const char *const *words)
{
    for (; *words != NULL; words++) {
        if (strstr(text, *words) != NULL) return true;
    }
    return false;
}

// See forecast.h.
forecast_icon_t forecast_icon_for_text(const char *text, bool daytime)
{
    static const char *const STORM[] = {"thunderstorm", "tstorm", NULL};
    static const char *const SNOW[] = {"snow", "sleet", "flurries", "blizzard", "ice", NULL};
    static const char *const RAIN[] = {"rain", "showers", "drizzle", NULL};
    static const char *const FOG[] = {"fog", "haze", "mist", "smoke", NULL};
    static const char *const PARTLY[] = {"partly", "mostly sunny", "mostly clear", NULL};
    char lower[96];
    size_t n = 0;
    for (; text != NULL && text[n] != '\0' && n < sizeof(lower) - 1; n++) lower[n] = (char)tolower((unsigned char)text[n]);
    lower[n] = '\0';
    if (contains_any(lower, STORM)) return FORECAST_ICON_STORM;
    if (contains_any(lower, SNOW)) return FORECAST_ICON_SNOW;
    if (contains_any(lower, RAIN)) return FORECAST_ICON_RAIN;
    if (contains_any(lower, FOG)) return FORECAST_ICON_FOG;
    // Before "cloudy", so that "Partly Cloudy" doesn't get the plain cloud.
    if (contains_any(lower, PARTLY)) return daytime ? FORECAST_ICON_CLOUD_SUN : FORECAST_ICON_CLOUD_MOON;
    if (strstr(lower, "cloudy") != NULL || strstr(lower, "overcast") != NULL) {
        return daytime ? FORECAST_ICON_CLOUD : FORECAST_ICON_CLOUD_MOON;
    }
    return daytime ? FORECAST_ICON_SUN : FORECAST_ICON_MOON;
}

// See forecast.h.
forecast_icon_t forecast_icon_for_wmo(int code, bool daytime)
{
    switch (code) {
    case 95: case 96: case 99: return FORECAST_ICON_STORM;
    case 71: case 73: case 75: case 77: case 85: case 86: return FORECAST_ICON_SNOW;
    case 51: case 53: case 55: case 56: case 57: case 61: case 63: case 65:
    case 66: case 67: case 80: case 81: case 82: return FORECAST_ICON_RAIN;
    case 45: case 48: return FORECAST_ICON_FOG;
    case 3: return daytime ? FORECAST_ICON_CLOUD : FORECAST_ICON_CLOUD_MOON;
    case 2: return daytime ? FORECAST_ICON_CLOUD_SUN : FORECAST_ICON_CLOUD_MOON;
    default: return daytime ? FORECAST_ICON_SUN : FORECAST_ICON_MOON;
    }
}

// A JSON number rounded to a whole one.
// item: may be NULL or null. Returns: the number, or FORECAST_NONE.
static int16_t whole(const cJSON *item)
{
    return cJSON_IsNumber(item) ? (int16_t)lround(item->valuedouble) : FORECAST_NONE;
}

// The last number in NWS wind text: "10 to 15 mph" gives 15.
// item: a JSON string or NULL. Returns: mph, or FORECAST_NONE.
static int16_t wind_from_text(const cJSON *item)
{
    int16_t result = FORECAST_NONE;
    if (!cJSON_IsString(item)) return result;
    for (const char *p = item->valuestring; *p != '\0';) {
        if (isdigit((unsigned char)*p)) {
            char *end;
            result = (int16_t)strtol(p, &end, 10);
            p = end;
        } else {
            p++;
        }
    }
    return result;
}

// Copies a compass point, leaving "" if it's missing or too long.
// out: 4 bytes. text: may be NULL. Returns: nothing (void).
static void copy_dir(char out[4], const char *text)
{
    out[0] = '\0';
    if (text != NULL && strlen(text) < 4) strcpy(out, text);
}

// The compass point of a JSON bearing in degrees.
// out: 4 bytes, "" if item isn't a number. Returns: nothing (void).
static void dir_from_degrees(char out[4], const cJSON *item)
{
    out[0] = '\0';
    if (cJSON_IsNumber(item)) strcpy(out, COMPASS[(int)floor(fmod(item->valuedouble, 360) / 22.5 + 0.5) & 15]);
}

// Adds one hour of data: starts a column on each step, and folds the rain
// chance of the hours between into it.
// out: updated. first: time of the first column, 0 until known; updated.
// now: hours that have already ended are skipped. hour: the hour's values.
// Returns: false once every column is complete.
static bool add_hour(forecast_t *out, int64_t *first, time_t now, const forecast_hour_t *hour)
{
    if (hour->time + 3600 <= (int64_t)now) return true;
    if (*first == 0) *first = hour->time;
    int64_t offset = (hour->time - *first) / 3600;
    int64_t column = offset / FORECAST_HOUR_STEP;
    if (column >= FORECAST_HOURS) return false;
    if (offset % FORECAST_HOUR_STEP == 0 && column == out->hour_count) {
        out->hours[out->hour_count++] = *hour;
    } else if (column < out->hour_count && hour->pop > out->hours[column].pop) {
        out->hours[column].pop = hour->pop;
    }
    return true;
}

// See forecast.h.
bool forecast_parse_nws_points(const char *json, char *daily, char *hourly, size_t size)
{
    cJSON *root = cJSON_Parse(json);
    const cJSON *props = cJSON_GetObjectItemCaseSensitive(root, "properties");
    const cJSON *d = cJSON_GetObjectItemCaseSensitive(props, "forecast");
    const cJSON *h = cJSON_GetObjectItemCaseSensitive(props, "forecastHourly");
    bool ok = cJSON_IsString(d) && cJSON_IsString(h) && strlen(d->valuestring) < size && strlen(h->valuestring) < size;
    if (ok) {
        strcpy(daily, d->valuestring);
        strcpy(hourly, h->valuestring);
    }
    cJSON_Delete(root);
    return ok;
}

// The properties.periods array of an NWS forecast.
// root: parsed response, may be NULL. Returns: the array, or NULL.
static const cJSON *nws_periods(const cJSON *root)
{
    return cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(root, "properties"), "periods");
}

// An NWS period's temperature in °F.
// period: one entry of periods. Returns: °F, or FORECAST_NONE.
static int16_t nws_temp_f(const cJSON *period)
{
    const cJSON *temp = cJSON_GetObjectItemCaseSensitive(period, "temperature");
    const cJSON *unit = cJSON_GetObjectItemCaseSensitive(period, "temperatureUnit");
    if (cJSON_IsNumber(temp) && cJSON_IsString(unit) && strcmp(unit->valuestring, "C") == 0) {
        return (int16_t)lround(temp->valuedouble * 9 / 5 + 32);
    }
    return whole(temp);
}

// See forecast.h.
bool forecast_parse_nws_hourly(const char *json, time_t now, forecast_t *out)
{
    out->hour_count = 0;
    int64_t first = 0;
    cJSON *root = cJSON_Parse(json);
    const cJSON *period;
    cJSON_ArrayForEach(period, nws_periods(root)) {
        time_t start;
        if (!iso_time_parse(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(period, "startTime")), &start, NULL)) continue;
        bool daytime = !cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(period, "isDaytime"));
        const cJSON *pop = cJSON_GetObjectItemCaseSensitive(period, "probabilityOfPrecipitation");
        forecast_hour_t hour = {
            .time = start,
            .temp_f = nws_temp_f(period),
            .pop = whole(cJSON_GetObjectItemCaseSensitive(pop, "value")),
            .wind_mph = wind_from_text(cJSON_GetObjectItemCaseSensitive(period, "windSpeed")),
            .icon = (uint8_t)forecast_icon_for_text(
                cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(period, "shortForecast")), daytime),
        };
        copy_dir(hour.wind_dir, cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(period, "windDirection")));
        if (!add_hour(out, &first, now, &hour)) break;
    }
    cJSON_Delete(root);
    return out->hour_count > 0;
}

// See forecast.h.
bool forecast_parse_nws_daily(const char *json, forecast_t *out)
{
    out->day_count = 0;
    cJSON *root = cJSON_Parse(json);
    const cJSON *period;
    cJSON_ArrayForEach(period, nws_periods(root)) {
        int32_t local_day;
        if (!iso_time_parse(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(period, "startTime")), NULL, &local_day)) continue;
        bool new_day = out->day_count == 0 || out->days[out->day_count - 1].day != local_day;
        if (new_day) {
            if (out->day_count == FORECAST_DAYS) break;
            out->days[out->day_count++] = (forecast_day_t){
                .day = local_day, .high_f = FORECAST_NONE, .low_f = FORECAST_NONE, .wind_mph = FORECAST_NONE};
        }
        forecast_day_t *day = &out->days[out->day_count - 1];
        bool daytime = !cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(period, "isDaytime"));
        if (daytime) day->high_f = nws_temp_f(period);
        else day->low_f = nws_temp_f(period);
        // The day period describes the day; a night one only when it's all
        // there is ("Tonight" as the first period).
        if (daytime || new_day) {
            day->icon = (uint8_t)forecast_icon_for_text(
                cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(period, "shortForecast")), daytime);
            day->wind_mph = wind_from_text(cJSON_GetObjectItemCaseSensitive(period, "windSpeed"));
            copy_dir(day->wind_dir, cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(period, "windDirection")));
        }
    }
    cJSON_Delete(root);
    return out->day_count > 0;
}

// One element of a named array in an Open-Meteo block.
// block: "hourly" or "daily", may be NULL. name: the array. i: index.
// Returns: the item, or NULL if absent.
static const cJSON *at(const cJSON *block, const char *name, int i)
{
    return cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(block, name), i);
}

// See forecast.h.
bool forecast_parse_open_meteo(const char *json, time_t now, forecast_t *out)
{
    out->hour_count = 0;
    out->day_count = 0;
    cJSON *root = cJSON_Parse(json);
    // timezone=auto makes every time local, so take the offset back off.
    const cJSON *offset_item = cJSON_GetObjectItemCaseSensitive(root, "utc_offset_seconds");
    long offset = cJSON_IsNumber(offset_item) ? (long)offset_item->valuedouble : 0;

    const cJSON *hourly = cJSON_GetObjectItemCaseSensitive(root, "hourly");
    int hours = cJSON_GetArraySize(cJSON_GetObjectItemCaseSensitive(hourly, "time"));
    int64_t first = 0;
    for (int i = 0; i < hours; i++) {
        time_t local;
        if (!iso_time_parse(cJSON_GetStringValue(at(hourly, "time", i)), &local, NULL)) continue;
        const cJSON *code = at(hourly, "weather_code", i);
        const cJSON *temp = at(hourly, "temperature_2m", i);
        // Past a short-range model's horizon every value is null.
        if (!cJSON_IsNumber(code) && !cJSON_IsNumber(temp)) continue;
        const cJSON *is_day = at(hourly, "is_day", i);
        bool daytime = !cJSON_IsNumber(is_day) || is_day->valueint == 1;
        forecast_hour_t hour = {
            .time = (int64_t)local - offset,
            .temp_f = whole(temp),
            .pop = whole(at(hourly, "precipitation_probability", i)),
            .wind_mph = whole(at(hourly, "wind_speed_10m", i)),
            .icon = (uint8_t)forecast_icon_for_wmo(cJSON_IsNumber(code) ? code->valueint : 0, daytime),
        };
        dir_from_degrees(hour.wind_dir, at(hourly, "wind_direction_10m", i));
        if (!add_hour(out, &first, now, &hour)) break;
    }

    const cJSON *daily = cJSON_GetObjectItemCaseSensitive(root, "daily");
    int days = cJSON_GetArraySize(cJSON_GetObjectItemCaseSensitive(daily, "time"));
    for (int i = 0; i < days && out->day_count < FORECAST_DAYS; i++) {
        int32_t local_day;
        if (!iso_time_parse(cJSON_GetStringValue(at(daily, "time", i)), NULL, &local_day)) continue;
        const cJSON *code = at(daily, "weather_code", i);
        forecast_day_t day = {
            .day = local_day,
            .high_f = whole(at(daily, "temperature_2m_max", i)),
            .low_f = whole(at(daily, "temperature_2m_min", i)),
            .wind_mph = whole(at(daily, "wind_speed_10m_max", i)),
            .icon = (uint8_t)forecast_icon_for_wmo(cJSON_IsNumber(code) ? code->valueint : 0, true),
        };
        if (!cJSON_IsNumber(code) && day.high_f == FORECAST_NONE && day.low_f == FORECAST_NONE) continue;
        dir_from_degrees(day.wind_dir, at(daily, "wind_direction_10m_dominant", i));
        out->days[out->day_count++] = day;
    }
    cJSON_Delete(root);
    return out->hour_count > 0 || out->day_count > 0;
}
