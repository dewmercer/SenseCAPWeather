// seeed_studio/shared/weather_core/net/http.h
// Purpose:
//   The one HTTPS client every request goes through, whichever service it's to.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"

// A request. Leave out what isn't needed: zero and NULL are the defaults.
typedef struct {
    const char *url;           // whole address; must not be NULL
    const char *accept;        // Accept header, or NULL for none
    const char *authorization; // Authorization header, or NULL for none
    const char *user_agent;    // how to introduce the device, or NULL for ESP-IDF's default
    const char *json;          // body to POST, or NULL for a GET
    size_t header_bytes;       // room for one reply header, bytes, or 0 for ESP-IDF's default
    // Whether a failure's log line has the whole address and the server's
    // answer. Leave it false if either can hold the station's position.
    bool log_details;
} http_request_t;

// Makes a request and waits for the whole reply. Uses about 8 KB of stack.
// The reply is kept in PSRAM, as internal memory is needed for TLS.
// request: must not be NULL.
// body: receives the NUL-terminated reply, to be released with free(); NULL
// unless ESP_OK is returned. Must not be NULL.
// status: receives the HTTP status, or 0 if there was none; may be NULL.
// Returns: ESP_OK for a complete reply with status 200, ESP_ERR_NO_MEM,
// ESP_ERR_INVALID_SIZE if the reply was over 1 MB, ESP_ERR_INVALID_RESPONSE if
// it was empty, ESP_FAIL for another status, or the connection's error.
esp_err_t http_fetch(const http_request_t *request, char **body, int *status);
