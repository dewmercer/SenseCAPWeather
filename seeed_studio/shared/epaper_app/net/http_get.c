// seeed_studio/shared/epaper_app/net/http_get.c
// Purpose:
//   Implementation of net/http_get.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "net/http_get.h"

#include "board/board_config.h"
#include "net/http.h"

// Room for one reply header, bytes: NWS sends long ones.
#define HEADER_BYTES 4096

// See http_get.h.
esp_err_t http_get(const char *url, const char *accept, char **body, int *status)
{
    const http_request_t request = {
        .url = url,
        .accept = accept,
        .user_agent = BOARD_USER_AGENT,
        .header_bytes = HEADER_BYTES,
    };
    return http_fetch(&request, body, status);
}
