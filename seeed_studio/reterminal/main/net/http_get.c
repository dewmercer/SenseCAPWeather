// seeed_studio/reterminal/main/net/http_get.c
// Purpose:
//   Implementation of net/http_get.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "net/http_get.h"

#include <stdlib.h>
#include <string.h>

#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"

// Log tag.
static const char *TAG = "http_get";
// How this device introduces itself; the National Weather Service requires it.
#if BOARD_XIAO75
#define USER_AGENT "SenseCAP_Weather-XIAO75/1.0 (self-hosted personal weather dashboard)"
#else
#define USER_AGENT "SenseCAP_Weather-reTerminal/1.0 (self-hosted personal weather dashboard)"
#endif
// Longest silence allowed from the server, ms.
#define TIMEOUT_MS 15000
// First buffer size, bytes; doubled as needed.
#define FIRST_BYTES (32 * 1024)
// Largest response accepted, bytes. NWS's hourly forecast is about 160 KB.
#define MAX_BYTES (1024 * 1024)

// A response being received.
typedef struct {
    char *data;      // PSRAM buffer, NUL-terminated; NULL before the first byte
    size_t length;   // bytes received
    size_t capacity; // size of data
    esp_err_t error; // ESP_OK, or why bytes were dropped
} response_t;

// Collects the body. event: from esp_http_client; user_data is a response_t.
// Returns: ESP_OK always; a failure is kept in the response.
static esp_err_t on_event(esp_http_client_event_t *event)
{
    response_t *r = event->user_data;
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

// See http_get.h.
esp_err_t http_get(const char *url, const char *accept, char **body, int *status)
{
    response_t response = {0};
    *body = NULL;
    if (status != NULL) *status = 0;
    const esp_http_client_config_t config = {
        .url = url,
        .user_agent = USER_AGENT,
        .timeout_ms = TIMEOUT_MS,
        .event_handler = on_event,
        .user_data = &response,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .buffer_size = 4096, // NWS sends long headers
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == NULL) return ESP_ERR_NO_MEM;
    esp_http_client_set_header(client, "Accept", accept);
    esp_err_t err = esp_http_client_perform(client);
    int code = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);

    if (err == ESP_OK && status != NULL) *status = code;
    if (err == ESP_OK && code != 200) err = ESP_FAIL;
    if (err == ESP_OK) err = response.error;
    if (err == ESP_OK && response.data == NULL) err = ESP_ERR_INVALID_SIZE;
    if (err != ESP_OK) {
        // The address holds the station's position, so only log the host.
        ESP_LOGW(TAG, "%.40s: %s (HTTP %d)", url, esp_err_to_name(err), code);
        free(response.data);
        return err;
    }
    *body = response.data;
    return ESP_OK;
}
