// seeed_studio/shared/weather_core/net/sensecap_client.c
// Purpose:
//   Implementation of net/sensecap_client.h: authorization, HTTPS requests and JSON parsing.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "sensecap_client.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "esp_log.h"
#include "mbedtls/base64.h"
#include "cJSON.h"
#include "format/iso_time.h"
#include "format/measurement.h"
#include "net/http.h"

// ESP_LOG tag for every log line this file emits. Fixed string, never
// changes at runtime.
static const char *TAG = "sensecap_client";

// SenseCAP Open API base URL — mirrors SenseCAPClient.swift's `host`.
// Fixed string; every request in this file is built by appending an
// endpoint path and query string to this.
static const char *HOST = "https://sensecap.seeed.cc/openapi";

// Buffer sizes for build_basic_auth_header() below, derived from
// sensecap_credentials_t's own field limits rather than picked by eye, so
// they can't fall behind a future credential-length change.
//
// Longest "<api_id>:<api_key>" string the struct can hold, plus its NUL:
// each field already includes room for its own terminator, so the two
// maxima plus one covers the ':' and the single trailing NUL.
#define AUTH_PLAIN_BUF_LEN (CREDS_API_ID_MAX_LEN + CREDS_API_KEY_MAX_LEN + 1)
// Base64 expands 3 input bytes to 4 output bytes; mbedtls_base64_encode()
// additionally writes a NUL terminator and refuses to write anything at
// all unless the destination has room for both.
#define AUTH_B64_BUF_LEN (4 * ((AUTH_PLAIN_BUF_LEN + 2) / 3) + 1)
// "Basic " prefix + the base64 blob + NUL.
#define AUTH_HEADER_BUF_LEN (sizeof("Basic ") + AUTH_B64_BUF_LEN)

// Builds the "Basic <base64(apiID:apiKey)>" header value — mirrors
// SenseCAPClient.swift's authorize(_:).
// creds: pointer to the credential set to encode; must not be NULL, and
// its api_id/api_key fields are expected to already be NUL-terminated
// and within their CREDS_API_ID_MAX_LEN/CREDS_API_KEY_MAX_LEN limits
// (guaranteed by sensecap_credentials_t's field sizes).
// out: caller-owned buffer the resulting "Basic ..." header value is
// written into (NUL-terminated); must not be NULL.
// out_size: capacity of `out` in bytes. Must be at least
// AUTH_HEADER_BUF_LEN, which is sized for the longest credential pair
// sensecap_credentials_t can hold; every call site in this file declares
// its buffer as char[AUTH_HEADER_BUF_LEN]. A too-small out_size truncates
// the result via snprintf()'s own truncation behavior (no explicit error
// is raised) — which would produce an Authorization header SenseCAP
// rejects, hence the fixed-size buffers.
// Returns: nothing (void). On any base64 failure `out` is set to the
// empty string rather than left holding stack garbage, so a caller that
// ignores the (absent) return value still sends a well-formed — if
// unauthorized — request rather than leaking uninitialized memory.
static void build_basic_auth_header(const sensecap_credentials_t *creds, char *out, size_t out_size)
{
    char plain[AUTH_PLAIN_BUF_LEN];
    snprintf(plain, sizeof(plain), "%s:%s", creds->api_id, creds->api_key);

    unsigned char encoded[AUTH_B64_BUF_LEN];
    size_t encoded_len = 0;
    // The full sizeof(encoded) is passed, not sizeof(encoded) - 1:
    // mbedtls_base64_encode() writes its own NUL terminator and needs
    // room for it, and on a too-small destination it writes *nothing*
    // while setting encoded_len to the size it would have needed — so
    // shaving a byte off here used to risk both a truncated header and an
    // out-of-bounds `encoded[encoded_len] = 0` write past the buffer.
    // AUTH_B64_BUF_LEN makes that impossible for any credential pair the
    // struct can hold, and the status check below covers the rest.
    int status = mbedtls_base64_encode(encoded, sizeof(encoded), &encoded_len,
                                       (const unsigned char *)plain, strlen(plain));
    if (status != 0 || encoded_len >= sizeof(encoded)) {
        ESP_LOGE(TAG, "failed to base64-encode SenseCAP credentials (mbedtls status %d)", status);
        if (out_size > 0) {
            out[0] = '\0';
        }
        return;
    }
    encoded[encoded_len] = '\0';

    snprintf(out, out_size, "Basic %s", (const char *)encoded);
}

// Makes one request to the SenseCAP API and parses the reply.
// creds: the station's credentials; must not be NULL.
// endpoint: what to ask for, with any query, such as "view_devices"; at most
// 255 characters; must not be NULL.
// post_body: NUL-terminated JSON to POST, or NULL to GET.
// root: receives the whole reply, to be released with cJSON_Delete(); NULL
// unless ESP_OK is returned.
// Returns: ESP_OK if SenseCAP reports success (code "0");
// ESP_ERR_INVALID_RESPONSE if it reports an error, such as wrong credentials,
// or the reply isn't JSON; otherwise http_fetch()'s error.
static esp_err_t call_api(const sensecap_credentials_t *creds, const char *endpoint, const char *post_body, cJSON **root)
{
    *root = NULL;
    char url[320];
    snprintf(url, sizeof(url), "%s/%s", HOST, endpoint);
    char auth_header[AUTH_HEADER_BUF_LEN];
    build_basic_auth_header(creds, auth_header, sizeof(auth_header));

    char *body;
    const http_request_t request = {.url = url, .authorization = auth_header, .json = post_body, .log_details = true};
    esp_err_t err = http_fetch(&request, &body, NULL);
    if (err != ESP_OK) {
        return err;
    }
    cJSON *reply = cJSON_Parse(body);
    free(body);
    if (reply == NULL) {
        ESP_LOGE(TAG, "malformed JSON from %s", endpoint);
        return ESP_ERR_INVALID_RESPONSE;
    }
    const cJSON *code = cJSON_GetObjectItemCaseSensitive(reply, "code");
    if (!cJSON_IsString(code) || strcmp(code->valuestring, "0") != 0) {
        const cJSON *msg = cJSON_GetObjectItemCaseSensitive(reply, "msg");
        ESP_LOGE(TAG, "SenseCAP API error for %s: %s", endpoint, cJSON_IsString(msg) ? msg->valuestring : "(no message)");
        cJSON_Delete(reply);
        return ESP_ERR_INVALID_RESPONSE;
    }
    *root = reply;
    return ESP_OK;
}

// See sensecap_client.h for this function's full argument/return-value
// contract.
esp_err_t sensecap_client_fetch_latest_readings(const sensecap_credentials_t *creds,
                                                 sensecap_reading_t *out_readings,
                                                 size_t max_readings,
                                                 size_t *out_count)
{
    *out_count = 0;

    char endpoint[128];
    snprintf(endpoint, sizeof(endpoint), "view_latest_telemetry_data?device_eui=%s", creds->device_eui);

    cJSON *root;
    esp_err_t err = call_api(creds, endpoint, NULL, &root);
    if (err != ESP_OK) {
        return err;
    }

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
    *out_count = 0;

    char endpoint[256];
    snprintf(endpoint, sizeof(endpoint),
             "list_telemetry_data?device_eui=%s&measurement_id=%s&time_start=%lld&time_end=%lld&limit=%d",
             creds->device_eui, measurement_id,
             (long long)start * 1000LL, (long long)end * 1000LL, limit);

    cJSON *root;
    esp_err_t err = call_api(creds, endpoint, NULL, &root);
    if (err != ESP_OK) {
        return err;
    }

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

    char post_body[96];
    snprintf(post_body, sizeof(post_body), "{\"device_euis\":[\"%s\"]}", creds->device_eui);

    cJSON *root;
    esp_err_t err = call_api(creds, "view_devices", post_body, &root);
    if (err != ESP_OK) {
        return err;
    }

    const cJSON *devices = cJSON_GetObjectItemCaseSensitive(root, "data");
    const cJSON *first = cJSON_GetArrayItem(devices, 0);
    if (first == NULL) {
        ESP_LOGW(TAG, "SenseCAP has no device record for %s", creds->device_eui);
        cJSON_Delete(root);
        return ESP_ERR_NOT_FOUND;
    }

    const cJSON *position = cJSON_GetObjectItemCaseSensitive(first, "position");
    const cJSON *latitude = cJSON_GetObjectItemCaseSensitive(position, "latitude");
    const cJSON *longitude = cJSON_GetObjectItemCaseSensitive(position, "longitude");
    if (cJSON_IsNumber(latitude) && cJSON_IsNumber(longitude)) {
        out->has_position = true;
        out->latitude = latitude->valuedouble;
        out->longitude = longitude->valuedouble;
    } else {
        ESP_LOGW(TAG, "SenseCAP has no position on file for %s", creds->device_eui);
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

    char post_body[96];
    snprintf(post_body, sizeof(post_body), "{\"device_euis\":[\"%s\"]}", creds->device_eui);

    cJSON *root;
    esp_err_t err = call_api(creds, "view_device_running_status", post_body, &root);
    if (err != ESP_OK) {
        return err;
    }
    const cJSON *first = cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(root, "data"), 0);
    if (!cJSON_IsObject(first)) {
        cJSON_Delete(root);
        return ESP_ERR_NOT_FOUND;
    }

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
