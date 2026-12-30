// seeed_studio/shared/weather_core/net/sensecap_client.c
// Purpose:
//   Implementation of net/sensecap_client.h: authorization, HTTPS requests and JSON parsing.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "net/sensecap_client.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "esp_log.h"
#include "format/iso_time.h"
#include "format/measurement.h"
#include "mbedtls/base64.h"
#include "net/http.h"

// Log tag.
static const char *TAG = "sensecap_client";
// Start of every address; an endpoint's name follows. Mirrors SenseCAPClient.swift's `host`.
#define HOST "https://sensecap.seeed.cc/openapi/"

// Longest "<api_id>:<api_key>" that sensecap_credentials_t can hold, with its
// NUL: both sizes include a NUL, which makes room for the colon.
#define AUTH_PLAIN_BYTES (CREDS_API_ID_MAX_LEN + CREDS_API_KEY_MAX_LEN)
// The same in base64, which writes 4 bytes for every 3, with its NUL.
#define AUTH_BASE64_BYTES (4 * ((AUTH_PLAIN_BYTES + 2) / 3) + 1)
// What comes before it in the header.
#define AUTH_PREFIX "Basic "
// Size of the Authorization header's value, NUL included.
#define AUTH_BYTES (sizeof(AUTH_PREFIX) - 1 + AUTH_BASE64_BYTES)

// Builds the Authorization header, "Basic <base64(api_id:api_key)>".
// creds: must not be NULL. out: receives it, or "" if it couldn't be encoded, so
// the request is refused rather than sending what was in memory.
// Returns: nothing (void).
static void authorization(const sensecap_credentials_t *creds, char out[AUTH_BYTES])
{
    char plain[AUTH_PLAIN_BYTES];
    size_t length = 0;
    snprintf(plain, sizeof(plain), "%s:%s", creds->api_id, creds->api_key);
    strcpy(out, AUTH_PREFIX);
    // Given too little room this writes nothing, not even a NUL; the sizes above rule that out.
    const int status = mbedtls_base64_encode((unsigned char *)out + strlen(AUTH_PREFIX), AUTH_BASE64_BYTES, &length,
                                             (const unsigned char *)plain, strlen(plain));
    if (status != 0) {
        ESP_LOGE(TAG, "can't encode the credentials (%d)", status);
        out[0] = '\0';
    }
}

// Calls one endpoint and checks SenseCAP's own result code.
// creds: must not be NULL. endpoint: its name, for the log. query: what follows
// the name in the address, or "". json: body to POST, or NULL to GET.
// root: receives the parsed reply, to be released with cJSON_Delete(); NULL
// unless ESP_OK is returned.
// Returns: ESP_OK, ESP_ERR_INVALID_RESPONSE if SenseCAP answered with an error or
// something unreadable, or http_fetch()'s error.
static esp_err_t call_api(const sensecap_credentials_t *creds, const char *endpoint, const char *query, const char *json,
                          cJSON **root)
{
    char url[320], auth[AUTH_BYTES];
    *root = NULL;
    snprintf(url, sizeof(url), HOST "%s%s", endpoint, query);
    authorization(creds, auth);
    char *body;
    const http_request_t request = {.name = endpoint, .url = url, .authorization = auth, .json = json, .log_reply = true};
    const esp_err_t err = http_fetch(&request, &body, NULL);
    if (err != ESP_OK) return err;

    cJSON *reply = cJSON_Parse(body);
    const cJSON *code = cJSON_GetObjectItemCaseSensitive(reply, "code");
    if (!cJSON_IsString(code) || strcmp(code->valuestring, "0") != 0) {
        const cJSON *message = cJSON_GetObjectItemCaseSensitive(reply, "msg");
        ESP_LOGE(TAG, "%s: %s", endpoint, reply == NULL ? "malformed JSON" : cJSON_IsString(message) ? message->valuestring
                                                                                                     : "no result code");
        cJSON_Delete(reply);
        free(body);
        return ESP_ERR_INVALID_RESPONSE;
    }
    free(body);
    *root = reply;
    return ESP_OK;
}

// Calls an endpoint that takes a list of devices, asking about one.
// creds, endpoint, root: as for call_api(). first: receives the device's
// record, part of root. Returns: as call_api(), or ESP_ERR_NOT_FOUND if there's no record.
static esp_err_t call_device_api(const sensecap_credentials_t *creds, const char *endpoint, cJSON **root, const cJSON **first)
{
    char json[96];
    snprintf(json, sizeof(json), "{\"device_euis\":[\"%s\"]}", creds->device_eui);
    const esp_err_t err = call_api(creds, endpoint, "", json, root);
    if (err != ESP_OK) return err;
    *first = cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(*root, "data"), 0);
    if (cJSON_IsObject(*first)) return ESP_OK;
    ESP_LOGW(TAG, "%s: no record of this station", endpoint);
    cJSON_Delete(*root);
    *root = NULL;
    return ESP_ERR_NOT_FOUND;
}

// See sensecap_client.h for this function's full argument/return-value
// contract.
esp_err_t sensecap_client_fetch_latest_readings(const sensecap_credentials_t *creds,
                                                 sensecap_reading_t *out_readings,
                                                 size_t max_readings,
                                                 size_t *out_count)
{
    char query[64];
    cJSON *root;
    *out_count = 0;
    snprintf(query, sizeof(query), "?device_eui=%s", creds->device_eui);
    const esp_err_t err = call_api(creds, "view_latest_telemetry_data", query, NULL, &root);
    if (err != ESP_OK) return err;

    const cJSON *channels = cJSON_GetObjectItemCaseSensitive(root, "data");
    const cJSON *channel;
    cJSON_ArrayForEach(channel, channels) {
        const cJSON *points = cJSON_GetObjectItemCaseSensitive(channel, "points");
        const cJSON *point;
        cJSON_ArrayForEach(point, points) {
            if (*out_count >= max_readings) {
                break;
            }
            const cJSON *measurement_id = cJSON_GetObjectItemCaseSensitive(point, "measurement_id");
            const cJSON *measurement_value = cJSON_GetObjectItemCaseSensitive(point, "measurement_value");
            const cJSON *time_field = cJSON_GetObjectItemCaseSensitive(point, "time");
            if (!cJSON_IsString(measurement_id) || !cJSON_IsNumber(measurement_value) || !cJSON_IsString(time_field)) {
                continue; // matches SenseCAPClient.swift's `guard let value = point.measurementValue else { continue }`
            }

            sensecap_reading_t *reading = &out_readings[*out_count];
            memset(reading, 0, sizeof(*reading));
            strncpy(reading->measurement_id, measurement_id->valuestring, sizeof(reading->measurement_id) - 1);

            const measurement_info_t *info = measurement_info_for(measurement_id->valuestring);
            strncpy(reading->label, info->label, sizeof(reading->label) - 1);
            strncpy(reading->unit, info->unit, sizeof(reading->unit) - 1);

            reading->value = measurement_value->valuedouble;
            reading->time = iso_time_utc(time_field->valuestring);
            (*out_count)++;
        }
    }

    cJSON_Delete(root);
    return ESP_OK;
}

// Fixed 24h lookback / record-count cap — this used to be one of three
// presets (24h/7d/30d, mirroring HistoryRange in Reading.swift), but 7d
// and 30d never worked reliably on this device and were dropped rather
// than left in as unreachable, undiagnosed dead code — see
// seeed_studio/indicator/README.md's "History is 24h only".
//
// Lookback window, in seconds, for sensecap_client_fetch_history()'s
// time_start/time_end query. Fixed at 24 * 3600 = 86400 (24 hours); not
// user-configurable.
#define HISTORY_SPAN_SECONDS (24L * 3600L)
// Maximum number of history points requested from SenseCAP's
// list_telemetry_data endpoint via its `limit` query parameter. Fixed at
// 288 (24 hours of data at SenseCAP's ~5-minute reporting cadence); not
// user-configurable. A response with fewer points than this is normal
// (SenseCAP may not have reported that often); more than this can't
// happen since it's the request's own upper bound.
#define HISTORY_LIMIT 288

// Fetches one measurement's readings in [start, end] — the shared body of
// sensecap_client_fetch_history() (a trailing 24-hour window) and
// sensecap_client_fetch_history_range() (an arbitrary one).
// creds/measurement_id/out_points/max_points/out_count: as in
// sensecap_client_fetch_history().
// start/end: the window, real Unix seconds; start <= end.
// limit: the `limit` sent to SenseCAP, > 0.
// Returns: as sensecap_client_fetch_history().
static esp_err_t fetch_window(const sensecap_credentials_t *creds, const char *measurement_id,
                              time_t start, time_t end, int limit,
                              sensecap_history_point_t *out_points, size_t max_points, size_t *out_count)
{
    char query[200];
    cJSON *root;
    *out_count = 0;
    snprintf(query, sizeof(query), "?device_eui=%s&measurement_id=%s&time_start=%lld&time_end=%lld&limit=%d",
             creds->device_eui, measurement_id, (long long)start * 1000LL, (long long)end * 1000LL, limit);
    const esp_err_t err = call_api(creds, "list_telemetry_data", query, NULL, &root);
    if (err != ESP_OK) return err;

    // Shape: data.list = [ [[channel_index, measurement_id], ...],
    //                      [[[value, iso_time], ...], ...] ] — same
    // heterogeneous tuple-of-arrays shape SenseCAPClient.swift walks
    // dynamically rather than declaring a Codable struct for.
    const cJSON *data = cJSON_GetObjectItemCaseSensitive(root, "data");
    const cJSON *list = cJSON_GetObjectItemCaseSensitive(data, "list");
    const cJSON *series_lists = cJSON_GetArrayItem(list, 1);

    const cJSON *series;
    cJSON_ArrayForEach(series, series_lists) {
        const cJSON *entry;
        cJSON_ArrayForEach(entry, series) {
            if (*out_count >= max_points) {
                break;
            }
            const cJSON *value_item = cJSON_GetArrayItem(entry, 0);
            const cJSON *time_item = cJSON_GetArrayItem(entry, 1);
            if (!cJSON_IsNumber(value_item) || !cJSON_IsString(time_item)) {
                continue;
            }
            out_points[*out_count].value = value_item->valuedouble;
            out_points[*out_count].time = iso_time_utc(time_item->valuestring);
            (*out_count)++;
        }
    }
    cJSON_Delete(root);

    // Ascending by time — a simple insertion sort is fine at these sizes
    // (max_points is small, bounded by the caller's fixed-size array).
    for (size_t i = 1; i < *out_count; i++) {
        sensecap_history_point_t key = out_points[i];
        size_t j = i;
        while (j > 0 && out_points[j - 1].time > key.time) {
            out_points[j] = out_points[j - 1];
            j--;
        }
        out_points[j] = key;
    }
    return ESP_OK;
}

// See sensecap_client.h for this function's full argument/return-value
// contract.
esp_err_t sensecap_client_fetch_history(const sensecap_credentials_t *creds,
                                         const char *measurement_id,
                                         sensecap_history_point_t *out_points,
                                         size_t max_points,
                                         size_t *out_count,
                                         long lead_in_seconds)
{
    time_t now = time(NULL);
    long span_seconds = HISTORY_SPAN_SECONDS + (lead_in_seconds > 0 ? lead_in_seconds : 0);
    // Scaled with the window so a lead-in adds capacity for its own
    // readings rather than crowding out the 24 hours actually displayed.
    int limit = (int)((long long)HISTORY_LIMIT * span_seconds / HISTORY_SPAN_SECONDS);
    return fetch_window(creds, measurement_id, now - (time_t)span_seconds, now, limit,
                        out_points, max_points, out_count);
}

// See sensecap_client.h for this function's full argument/return-value
// contract.
esp_err_t sensecap_client_fetch_history_range(const sensecap_credentials_t *creds,
                                               const char *measurement_id, time_t start, time_t end,
                                               sensecap_history_point_t *out_points, size_t max_points,
                                               size_t *out_count)
{
    long span = (long)(end - start);
    int limit = (int)((long long)HISTORY_LIMIT * (span > 0 ? span : 1) / HISTORY_SPAN_SECONDS) + 1;
    return fetch_window(creds, measurement_id, start, end, limit, out_points, max_points, out_count);
}

// See sensecap_client.h for this function's full argument/return-value
// contract.
esp_err_t sensecap_client_fetch_device_info(const sensecap_credentials_t *creds, sensecap_device_info_t *out)
{
    memset(out, 0, sizeof(*out));
    cJSON *root;
    const cJSON *first;
    const esp_err_t err = call_device_api(creds, "view_devices", &root, &first);
    if (err != ESP_OK) return err;

    const cJSON *position = cJSON_GetObjectItemCaseSensitive(first, "position");
    const cJSON *latitude = cJSON_GetObjectItemCaseSensitive(position, "latitude");
    const cJSON *longitude = cJSON_GetObjectItemCaseSensitive(position, "longitude");
    if (cJSON_IsNumber(latitude) && cJSON_IsNumber(longitude)) {
        out->has_position = true;
        out->latitude = latitude->valuedouble;
        out->longitude = longitude->valuedouble;
    } else {
        ESP_LOGW(TAG, "SenseCAP has no position on file for this station");
    }

    const cJSON *name = cJSON_GetObjectItemCaseSensitive(first, "device_name");
    if (cJSON_IsString(name)) {
        strncpy(out->name, name->valuestring, sizeof(out->name) - 1);
    }

    cJSON_Delete(root);
    return ESP_OK;
}

// Reads an integer field of a cJSON object.
// object: the object to read from; may be NULL (then `fallback` is returned).
// name: the field name; must not be NULL.
// fallback: the value returned when the field is missing or not a number.
// Returns: the field's value truncated to int, or `fallback`.
static int json_int_field(const cJSON *object, const char *name, int fallback)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, name);
    return cJSON_IsNumber(item) ? (int)item->valuedouble : fallback;
}

// See sensecap_client.h for this function's full contract.
esp_err_t sensecap_client_fetch_station_status(const sensecap_credentials_t *creds,
                                                sensecap_station_status_t *out)
{
    memset(out, 0, sizeof(*out));
    out->battery_percent = -1;
    cJSON *root;
    const cJSON *first;
    const esp_err_t err = call_device_api(creds, "view_device_running_status", &root, &first);
    if (err != ESP_OK) return err;

    // online_status 1 = online; a missing field counts as online, so a
    // shape change can't raise a false "offline" warning.
    out->online = json_int_field(first, "online_status", 1) != 0;
    out->battery_low = json_int_field(first, "battery_status", 1) == 0;
    out->battery_percent = json_int_field(first, "battery_digit", -1);
    int frequency = json_int_field(first, "report_frequency", 0);
    out->report_interval_minutes = frequency > 0 ? frequency : 0;

    cJSON_Delete(root);
    return ESP_OK;
}
