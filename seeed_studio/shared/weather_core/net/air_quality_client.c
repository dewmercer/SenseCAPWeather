// seeed_studio/shared/weather_core/net/air_quality_client.c
// Purpose:
//   Implementation of net/air_quality_client.h: HTTPS requests and JSON parsing.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "air_quality_client.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "format/iso_time.h"
#include "net/http.h"

// Mirrors AirQualityClient.swift's `host`. Fixed string; every request
// in this file is built by appending a query string to this.
static const char *HOST = "https://air-quality-api.open-meteo.com/v1/air-quality";

// Makes one request to Open-Meteo, which needs no API key, and parses the reply.
// url: NUL-terminated full address; must not be NULL.
// root: receives the reply, to be released with cJSON_Delete(); NULL unless
// ESP_OK is returned.
// Returns: ESP_OK; http_fetch()'s error; or ESP_ERR_INVALID_RESPONSE if the
// reply isn't JSON.
static esp_err_t fetch_json(const char *url, cJSON **root)
{
    char *body;
    *root = NULL;
    const esp_err_t err = http_fetch(&(http_request_t){.url = url, .accept = "application/json"}, &body, NULL);
    if (err != ESP_OK) return err;
    *root = cJSON_Parse(body);
    free(body);
    return *root != NULL ? ESP_OK : ESP_ERR_INVALID_RESPONSE;
}

// See air_quality_client.h for this function's full argument/return-value
// contract.
esp_err_t air_quality_client_fetch_current(double latitude, double longitude, air_quality_reading_t *out)
{
    memset(out, 0, sizeof(*out));
    out->pm2_5 = -1;
    out->pm10 = -1;

    char url[256];
    snprintf(url, sizeof(url), "%s?latitude=%f&longitude=%f&current=us_aqi,pm2_5,pm10", HOST, latitude, longitude);

    cJSON *root;
    esp_err_t err = fetch_json(url, &root);
    if (err != ESP_OK) {
        return err;
    }

    const cJSON *current = cJSON_GetObjectItemCaseSensitive(root, "current");
    const cJSON *aqi = cJSON_GetObjectItemCaseSensitive(current, "us_aqi");
    const cJSON *time_field = cJSON_GetObjectItemCaseSensitive(current, "time");
    if (!cJSON_IsNumber(aqi) || !cJSON_IsString(time_field)) {
        cJSON_Delete(root);
        return ESP_ERR_INVALID_RESPONSE;
    }
    out->aqi = aqi->valueint;
    out->time = iso_time_utc(time_field->valuestring);

    const cJSON *pm2_5 = cJSON_GetObjectItemCaseSensitive(current, "pm2_5");
    if (cJSON_IsNumber(pm2_5)) {
        out->pm2_5 = pm2_5->valuedouble;
    }
    const cJSON *pm10 = cJSON_GetObjectItemCaseSensitive(current, "pm10");
    if (cJSON_IsNumber(pm10)) {
        out->pm10 = pm10->valuedouble;
    }

    cJSON_Delete(root);
    return ESP_OK;
}

// See air_quality_client.h for this function's full argument/return-value
// contract.
esp_err_t air_quality_client_fetch_utc_offset_seconds(double latitude, double longitude, long *out_offset_seconds)
{
    char url[192];
    // `current=us_aqi` is the smallest data field Open-Meteo's schema
    // will accept — this request only cares about the top-level
    // `utc_offset_seconds` field the `timezone=auto` parameter causes
    // Open-Meteo to include in every response, not the AQI value itself.
    snprintf(url, sizeof(url), "%s?latitude=%f&longitude=%f&current=us_aqi&timezone=auto", HOST, latitude,
             longitude);

    cJSON *root;
    esp_err_t err = fetch_json(url, &root);
    if (err != ESP_OK) {
        return err;
    }

    const cJSON *offset = cJSON_GetObjectItemCaseSensitive(root, "utc_offset_seconds");
    if (!cJSON_IsNumber(offset)) {
        cJSON_Delete(root);
        return ESP_ERR_INVALID_RESPONSE;
    }
    *out_offset_seconds = (long)offset->valuedouble;

    cJSON_Delete(root);
    return ESP_OK;
}

// Fixed 24h lookback — this used to be one of three presets (24h/7d/30d,
// mirroring AirQualityClient.swift's historyWindow(for:)), but 7d and 30d
// never worked reliably on this device and were dropped rather than left
// in as unreachable, undiagnosed dead code — see sensecap_client.h's
// fetch_history doc comment and seeed_studio/indicator/README.md's "History is 24h only".
//
// Lookback window, in seconds, used to trim Open-Meteo's returned hourly
// points down to exactly the last 24h (see the `point_time < start`
// check below). Fixed at 24 * 3600 = 86400 (24 hours); not
// user-configurable.
#define HISTORY_SPAN_SECONDS (24L * 3600L)
// Value sent as Open-Meteo's `past_days` query parameter, requesting
// hourly data starting 2 days before today. Fixed at 2 (not 1) so the
// request comfortably covers a full rolling 24h window regardless of
// what time of day "now" falls at — the code below then trims the
// response down to exactly HISTORY_SPAN_SECONDS via the point_time
// checks. Not user-configurable.
#define HISTORY_PAST_DAYS 2

// See air_quality_client.h for this function's full argument/return-value
// contract.
esp_err_t air_quality_client_fetch_history(double latitude, double longitude,
                                            sensecap_history_point_t *out_points,
                                            size_t max_points,
                                            size_t *out_count)
{
    *out_count = 0;

    char url[320];
    snprintf(url, sizeof(url),
             "%s?latitude=%f&longitude=%f&hourly=us_aqi&past_days=%d&forecast_days=1&timezone=UTC",
             HOST, latitude, longitude, HISTORY_PAST_DAYS);

    cJSON *root;
    esp_err_t err = fetch_json(url, &root);
    if (err != ESP_OK) {
        return err;
    }
    const cJSON *hourly = cJSON_GetObjectItemCaseSensitive(root, "hourly");
    const cJSON *times = cJSON_GetObjectItemCaseSensitive(hourly, "time");
    const cJSON *values = cJSON_GetObjectItemCaseSensitive(hourly, "us_aqi");
    if (!cJSON_IsArray(times) || !cJSON_IsArray(values)) {
        cJSON_Delete(root);
        return ESP_ERR_INVALID_RESPONSE;
    }

    time_t now = time(NULL);
    time_t start = now - HISTORY_SPAN_SECONDS;

    int count = cJSON_GetArraySize(times);
    int value_count = cJSON_GetArraySize(values);
    for (int i = 0; i < count && i < value_count && *out_count < max_points; i++) {
        const cJSON *time_item = cJSON_GetArrayItem(times, i);
        const cJSON *value_item = cJSON_GetArrayItem(values, i);
        if (!cJSON_IsString(time_item) || !cJSON_IsNumber(value_item)) {
            continue;
        }
        time_t point_time = iso_time_utc(time_item->valuestring);
        if (point_time < start || point_time > now) {
            continue; // trims to exactly the requested window, matching AirQualityClient.swift
        }
        out_points[*out_count].time = point_time;
        out_points[*out_count].value = value_item->valuedouble;
        (*out_count)++;
    }

    cJSON_Delete(root);
    // Open-Meteo already returns hourly points in ascending time order, so
    // no re-sort is needed here (unlike sensecap_client.c's
    // list_telemetry_data, whose series-of-series shape doesn't guarantee it).
    return ESP_OK;
}
