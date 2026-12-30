// seeed_studio/shared/epaper_app/net/position.h
// Purpose:
//   What every request to the National Weather Service needs: room for its
//   headers, and a position written the way it wants.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <math.h>
#include <stdio.h>
#include <string.h>

// Room for one of the headers NWS sends, which are long, bytes.
#define NWS_HEADER_BYTES 4096
// Room for position_format()'s result, bytes.
#define POSITION_BYTES 32

// Writes "latitude,longitude" with at most four decimals and no trailing
// zeros; NWS redirects or refuses anything else.
// latitude, longitude: degrees, any value. out: POSITION_BYTES bytes.
// Returns: out; an empty string if there's no such position (beyond 90 or 180
// degrees, or not a number).
static inline const char *position_format(double latitude, double longitude, char out[POSITION_BYTES])
{
    const double values[2] = {latitude, longitude};
    size_t used = 0;
    out[0] = '\0';
    if (!(fabs(latitude) <= 90 && fabs(longitude) <= 180)) return out; // also false for NaN
    for (int i = 0; i < 2; i++) {
        used += (size_t)snprintf(out + used, POSITION_BYTES - used, "%s%.4f", i ? "," : "", values[i]);
        while (out[used - 1] == '0') out[--used] = '\0';
        if (out[used - 1] == '.') out[--used] = '\0';
    }
    return out;
}
