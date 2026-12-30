// seeed_studio/shared/epaper_app/net/nws_alerts_client.c
// Purpose:
//   Implementation of net/nws_alerts_client.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "net/nws_alerts_client.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "net/http_get.h"
#include "net/position.h"

// See nws_alerts_client.h.
bool nws_alerts_client_fetch(double latitude, double longitude, time_t now, nws_alerts_t *out)
{
    char url[128], position[POSITION_BYTES], *body;
    snprintf(url, sizeof(url), "https://api.weather.gov/alerts/active?point=%s&status=actual",
             position_format(latitude, longitude, position));
    int status;
    if (http_get(url, "application/geo+json", &body, &status) == ESP_OK) {
        const bool parsed = nws_alerts_parse(body, now, out);
        free(body);
        return parsed;
    }
    if (status != 400) return false; // 400 means the point is outside NWS's area
    memset(out, 0, sizeof(*out));
    return true;
}
