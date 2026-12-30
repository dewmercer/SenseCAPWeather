// seeed_studio/shared/epaper_app/net/forecast_client.c
// Purpose:
//   Implementation of net/forecast_client.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "net/forecast_client.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "net/http.h"
#include "net/position.h"

// Log tag.
static const char *TAG = "forecast_client";
// Longest NWS forecast address kept, bytes.
#define URL_BYTES 160

// Asks NWS for one page. user_agent: as in the header. url: its address.
// body: receives it, to be released with free(); NULL on failure. Returns: true on success.
static bool get_nws(const char *user_agent, const char *url, char **body)
{
    const http_request_t request = {.name = "NWS forecast", .url = url, .accept = "application/geo+json",
                                    .user_agent = user_agent, .header_bytes = NWS_HEADER_BYTES};
    return http_fetch(&request, body, NULL) == ESP_OK;
}

// Fetches from NWS. user_agent, latitude, longitude, now, out: as in the header; out may be
// left partly filled on failure. Returns: true if both parts were read.
static bool fetch_nws(const char *user_agent, double latitude, double longitude, time_t now, forecast_t *out)
{
    char url[URL_BYTES], daily[URL_BYTES], hourly[URL_BYTES], position[POSITION_BYTES];
    snprintf(url, sizeof(url), "https://api.weather.gov/points/%s", position_format(latitude, longitude, position));
    char *body;
    if (!get_nws(user_agent, url, &body)) return false;
    bool ok = forecast_parse_nws_points(body, daily, hourly, URL_BYTES);
    free(body);
    if (!ok || !get_nws(user_agent, hourly, &body)) return false;
    ok = forecast_parse_nws_hourly(body, now, out);
    free(body);
    if (!ok || !get_nws(user_agent, daily, &body)) return false;
    ok = forecast_parse_nws_daily(body, out);
    free(body);
    out->source = FORECAST_SOURCE_NWS;
    return ok;
}

// Fetches from Open-Meteo. model: its model id, or "". Others as in the header.
// Returns: true if anything was read.
static bool fetch_open_meteo(const char *user_agent, double latitude, double longitude, time_t now, const char *model,
                             forecast_t *out)
{
    char url[640];
    snprintf(url, sizeof(url),
             "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
             "&hourly=temperature_2m,precipitation_probability,weather_code,is_day,wind_speed_10m,wind_direction_10m"
             "&daily=weather_code,temperature_2m_max,temperature_2m_min,wind_speed_10m_max,wind_direction_10m_dominant"
             "&temperature_unit=fahrenheit&wind_speed_unit=mph&forecast_days=%d&timezone=auto%s%s",
             latitude, longitude, FORECAST_DAYS, model[0] ? "&models=" : "", model);
    char *body;
    const http_request_t request = {.name = "Open-Meteo forecast", .url = url, .accept = "application/json",
                                    .user_agent = user_agent, .header_bytes = NWS_HEADER_BYTES};
    if (http_fetch(&request, &body, NULL) != ESP_OK) return false;
    bool ok = forecast_parse_open_meteo(body, now, out);
    free(body);
    out->source = FORECAST_SOURCE_OPEN_METEO;
    return ok;
}

// See forecast_client.h.
bool forecast_client_fetch(const char *user_agent, double latitude, double longitude, time_t now, const char *model,
                           forecast_t *out)
{
    forecast_t forecast = {0};
    bool ok = model[0] == '\0' && fetch_nws(user_agent, latitude, longitude, now, &forecast);
    if (!ok) {
        memset(&forecast, 0, sizeof(forecast));
        ok = fetch_open_meteo(user_agent, latitude, longitude, now, model, &forecast);
    }
    if (!ok) return false;
    snprintf(forecast.model, sizeof(forecast.model), "%s", model);
    *out = forecast;
    ESP_LOGI(TAG, "%u hours, %u days from %s", forecast.hour_count, forecast.day_count,
             forecast.source == FORECAST_SOURCE_NWS ? "NWS" : "Open-Meteo");
    return true;
}
