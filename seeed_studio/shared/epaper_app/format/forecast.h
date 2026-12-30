// seeed_studio/shared/epaper_app/format/forecast.h
// Purpose:
//   Forecast model for the Forecast page, and parsing of the NWS and Open-Meteo responses.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

// A C port of ios/SenseCAP_Weather/Models/Forecast.swift, NWSClient.swift and
// OpenMeteoForecastClient.swift, reduced to what the page shows. Pure: takes
// response text, does no networking (see net/forecast_client.h).

// Hourly columns on the page, FORECAST_HOUR_STEP hours apart (24 h in all).
#define FORECAST_HOURS 8
// Hours between two columns. Fixed.
#define FORECAST_HOUR_STEP 3
// Daily columns on the page.
#define FORECAST_DAYS 7
// Marks a temperature, wind or rain-chance figure the source didn't report.
#define FORECAST_NONE INT16_MIN

// Condition icons, matching WeatherIconKey in Forecast.swift.
typedef enum {
    FORECAST_ICON_STORM = 0,
    FORECAST_ICON_SNOW,
    FORECAST_ICON_RAIN,
    FORECAST_ICON_FOG,
    FORECAST_ICON_CLOUD,
    FORECAST_ICON_CLOUD_MOON,
    FORECAST_ICON_CLOUD_SUN,
    FORECAST_ICON_SUN,
    FORECAST_ICON_MOON,
} forecast_icon_t;

// Which service supplied the forecast.
typedef enum {
    FORECAST_SOURCE_NONE = 0, // no forecast yet
    FORECAST_SOURCE_NWS,
    FORECAST_SOURCE_OPEN_METEO,
} forecast_source_t;

// One hourly column. Temperatures are °F and winds mph, as both services send.
typedef struct {
    int64_t time;       // Unix seconds the hour starts at
    int16_t temp_f;     // or FORECAST_NONE
    int16_t pop;        // highest chance of rain in the step, 0-100 %, or FORECAST_NONE
    int16_t wind_mph;   // sustained wind (the top of an NWS range), or FORECAST_NONE
    uint8_t icon;       // a forecast_icon_t
    char wind_dir[4];   // compass point, English ("NW"), or ""
} forecast_hour_t;

// One daily column.
typedef struct {
    int32_t day;        // local day number (days since 1970-01-01)
    int16_t high_f;     // or FORECAST_NONE
    int16_t low_f;      // or FORECAST_NONE
    int16_t wind_mph;   // or FORECAST_NONE
    uint8_t icon;       // a forecast_icon_t
    char wind_dir[4];   // or ""
} forecast_day_t;

// Everything the Forecast page shows.
typedef struct {
    uint8_t source;     // a forecast_source_t
    uint8_t hour_count; // valid entries in hours, 0..FORECAST_HOURS
    uint8_t day_count;  // valid entries in days, 0..FORECAST_DAYS
    char model[24];     // Open-Meteo model id the user chose, or "" for automatic
    forecast_hour_t hours[FORECAST_HOURS];
    forecast_day_t days[FORECAST_DAYS];
} forecast_t;

// The icon for NWS's condition text; first keyword match wins.
// text: e.g. "Chance Rain Showers"; NULL counts as "". daytime: picks sun or moon.
// Returns: the icon.
forecast_icon_t forecast_icon_for_text(const char *text, bool daytime);

// The icon for a WMO weather code (Open-Meteo).
// code: any value; unknown codes count as clear. daytime: picks sun or moon.
// Returns: the icon.
forecast_icon_t forecast_icon_for_wmo(int code, bool daytime);

// Reads the two forecast addresses from an NWS /points response.
// json: response text. daily/hourly: buffers of `size` bytes each.
// Returns: true if both were present and fitted.
bool forecast_parse_nws_points(const char *json, char *daily, char *hourly, size_t size);

// Fills out->hours from an NWS hourly response, starting at the hour
// containing `now`.
// json: response text. now: Unix seconds. out: other fields are left alone.
// Returns: true if at least one hour was read.
bool forecast_parse_nws_hourly(const char *json, time_t now, forecast_t *out);

// Fills out->days from an NWS daily response, pairing its day and night
// periods by local date. json: response text. out: as above.
// Returns: true if at least one day was read.
bool forecast_parse_nws_daily(const char *json, forecast_t *out);

// Fills both from an Open-Meteo response requested with timezone=auto,
// temperature_unit=fahrenheit and wind_speed_unit=mph.
// json: response text. now: Unix seconds. out: source and model are left alone.
// Returns: true if at least one hour or day was read.
bool forecast_parse_open_meteo(const char *json, time_t now, forecast_t *out);
