// seeed_studio/shared/weather_core/net/retry.c
// Purpose:
//   Timing rules for trying things again: reconnecting to Wi-Fi, and repeating slow-changing lookups.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#include "net/retry.h"

// The first delay once quick retries are used up, milliseconds. Fixed.
#define FIRST_DELAY_MS 5000u

// The longest delay, milliseconds. Fixed.
#define LONGEST_DELAY_MS 60000u

// See retry.h.
uint32_t retry_wifi_delay_ms(unsigned failures)
{
    if (failures <= RETRY_WIFI_QUICK) return 0;
    uint32_t delay = FIRST_DELAY_MS;
    for (unsigned i = failures - RETRY_WIFI_QUICK; i > 1 && delay < LONGEST_DELAY_MS; i--) delay *= 2;
    return delay < LONGEST_DELAY_MS ? delay : LONGEST_DELAY_MS;
}

// See retry.h.
bool retry_due(int64_t last_s, int64_t now_s, int64_t interval_s)
{
    return last_s == RETRY_NEVER || now_s - last_s >= interval_s;
}
