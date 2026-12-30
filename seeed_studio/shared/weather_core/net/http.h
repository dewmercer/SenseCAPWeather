// seeed_studio/shared/weather_core/net/http.h
// Purpose:
//   Fetches a web page of any reasonable size into PSRAM. Every request to a
//   weather service goes through here.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"

// A request. Everything but name and url may be left out (NULL, 0 or false).
typedef struct {
    const char *name;          // what the log calls it, as the address holds a position or a station's EUI
    const char *url;           // the https:// address
    const char *accept;        // Accept header
    const char *authorization; // Authorization header
    const char *user_agent;    // how the device introduces itself; ESP-IDF's default if NULL
    const char *json;          // body to POST; NULL makes it a GET
    size_t header_bytes;       // room for one of the reply's headers; ESP-IDF's default (512) if 0
    bool log_reply;            // log the start of an error's text; only if it can't hold anything private
} http_request_t;

// Makes a request over HTTPS. Uses about 8 KB of stack.
// request: must not be NULL.
// body: receives the NUL-terminated reply, to be released with free(); NULL
// unless ESP_OK is returned.
// status: receives the HTTP status, or 0 if there was none; may be NULL.
// Returns: ESP_OK for a complete reply with status 200, ESP_ERR_NO_MEM,
// ESP_ERR_INVALID_SIZE if it was over 1 MB, ESP_ERR_INVALID_RESPONSE if it was
// empty, ESP_FAIL for another status, or the connection's error.
esp_err_t http_fetch(const http_request_t *request, char **body, int *status);
