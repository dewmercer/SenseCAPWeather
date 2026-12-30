// seeed_studio/shared/weather_core/net/http.c
// Purpose:
//   Implementation of net/http.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "net/http.h"

#include <stdlib.h>
#include <string.h>

#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"

// Log tag.
static const char *TAG = "http";
// Longest silence allowed from the server, ms.
#define TIMEOUT_MS 15000
// First buffer size, bytes; doubled as needed.
#define FIRST_BYTES (32 * 1024)
// Largest reply accepted, bytes. NWS's hourly forecast is about 160 KB, and
// SenseCAP's 48 hours of rain readings about 47 KB.
#define MAX_BYTES (1024 * 1024)
// Characters of an address that are logged when the rest is private: enough for the host.
#define HOST_CHARACTERS 40
// Most of a server's answer to log, bytes.
#define ANSWER_CHARACTERS 200

// A reply being received.
typedef struct {
    char *data;      // PSRAM buffer, NUL-terminated; NULL before the first byte
    size_t length;   // bytes received
    size_t capacity; // size of data
    esp_err_t error; // ESP_OK, or why bytes were dropped
} reply_t;

// Collects the body. event: from esp_http_client; user_data is a reply_t.
// Returns: ESP_OK always; a failure is kept in the reply.
static esp_err_t on_event(esp_http_client_event_t *event)
{
    reply_t *r = event->user_data;
    if (event->event_id != HTTP_EVENT_ON_DATA || r->error != ESP_OK) return ESP_OK;
    size_t needed = r->length + (size_t)event->data_len + 1;
    if (needed > r->capacity) {
        size_t capacity = r->capacity ? r->capacity : FIRST_BYTES;
        while (capacity < needed) capacity *= 2;
        char *bigger = capacity <= MAX_BYTES ? heap_caps_realloc(r->data, capacity, MALLOC_CAP_SPIRAM) : NULL;
        if (bigger == NULL) {
            r->error = capacity <= MAX_BYTES ? ESP_ERR_NO_MEM : ESP_ERR_INVALID_SIZE;
            return ESP_OK;
        }
        r->data = bigger;
        r->capacity = capacity;
    }
    memcpy(r->data + r->length, event->data, (size_t)event->data_len);
    r->length = needed - 1;
    r->data[r->length] = '\0';
    return ESP_OK;
}

// See http.h.
esp_err_t http_fetch(const http_request_t *request, char **body, int *status)
{
    reply_t reply = {0};
    *body = NULL;
    if (status != NULL) *status = 0;
    const esp_http_client_config_t config = {
        .url = request->url,
        .method = request->json != NULL ? HTTP_METHOD_POST : HTTP_METHOD_GET,
        .user_agent = request->user_agent,
        .timeout_ms = TIMEOUT_MS,
        .event_handler = on_event,
        .user_data = &reply,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .buffer_size = (int)request->header_bytes,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == NULL) return ESP_ERR_NO_MEM;
    if (request->accept != NULL) esp_http_client_set_header(client, "Accept", request->accept);
    if (request->authorization != NULL) esp_http_client_set_header(client, "Authorization", request->authorization);
    if (request->json != NULL) {
        esp_http_client_set_header(client, "Content-Type", "application/json");
        esp_http_client_set_post_field(client, request->json, (int)strlen(request->json));
    }
    esp_err_t err = esp_http_client_perform(client);
    const int code = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);

    if (err == ESP_OK && status != NULL) *status = code;
    if (err == ESP_OK && code != 200) err = ESP_FAIL;
    if (err == ESP_OK) err = reply.error;
    if (err == ESP_OK && reply.data == NULL) err = ESP_ERR_INVALID_RESPONSE;
    if (err != ESP_OK) {
        if (request->log_details) {
            ESP_LOGE(TAG, "%s: %s (HTTP %d) %.*s", request->url, esp_err_to_name(err), code, ANSWER_CHARACTERS,
                     reply.data != NULL ? reply.data : "");
        } else {
            ESP_LOGW(TAG, "%.*s: %s (HTTP %d)", HOST_CHARACTERS, request->url, esp_err_to_name(err), code);
        }
        free(reply.data);
        return err;
    }
    *body = reply.data;
    return ESP_OK;
}
