// seeed_studio/shared/epaper_app/net/http_get.h
// Purpose:
//   Fetches a web page of any reasonable size into PSRAM.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include "esp_err.h"

// Downloads a URL over HTTPS with net/http.h, giving this display's name, which
// the National Weather Service requires. Uses about 8 KB of stack.
// url: must not be NULL. accept: the Accept header.
// body: receives the NUL-terminated response, to be released with free(); NULL
// unless ESP_OK is returned.
// status: receives the HTTP status, or 0 if there was none; may be NULL.
// Returns: as http_fetch().
esp_err_t http_get(const char *url, const char *accept, char **body, int *status);
