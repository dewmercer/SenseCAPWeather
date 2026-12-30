// seeed_studio/shared/weather_core/host_tests/stub/net/sensecap_client.h
// Purpose:
//   Host stand-in for net/sensecap_client.h, declaring only the history-point type the
//   format/ modules need so they compile without ESP-IDF.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once
#include <time.h>
// Host stand-in for net/sensecap_client.h: only the history-point
// type the format/ modules use, without ESP-IDF's headers.
typedef struct {
    // Unix seconds (UTC) the point was recorded at.
    time_t time;
    // The value, in SenseCAP's native unit.
    double value;
} sensecap_history_point_t;
