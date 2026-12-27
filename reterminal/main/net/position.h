// reterminal/main/net/position.h
// Purpose:
//   Writes a position the way the National Weather Service wants it.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdio.h>
#include <string.h>

// Room for position_format()'s result, bytes.
#define POSITION_BYTES 32

// Writes "latitude,longitude" with at most four decimals and no trailing
// zeros; NWS redirects or refuses anything else.
// latitude, longitude: degrees. out: POSITION_BYTES bytes.
// Returns: out.
static inline const char *position_format(double latitude, double longitude, char out[POSITION_BYTES])
{
    const double values[2] = {latitude, longitude};
    size_t used = 0;
    for (int i = 0; i < 2; i++) {
        used += (size_t)snprintf(out + used, POSITION_BYTES - used, "%s%.4f", i ? "," : "", values[i]);
        while (out[used - 1] == '0') out[--used] = '\0';
        if (out[used - 1] == '.') out[--used] = '\0';
    }
    return out;
}
