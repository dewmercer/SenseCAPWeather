// seeed_studio/shared/weather_core/net/retry.h
// Purpose:
//   Interface to the timing rules for trying things again: reconnecting to Wi-Fi, and repeating slow-changing lookups.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stdint.h>

// Pure (no ESP-IDF), so host_tests/ covers it.

// How many failed connections in a row are retried at once, before the
// delays start. Fixed.
#define RETRY_WIFI_QUICK 10u

// retry_due()'s last_s for something that has never been done. Fixed.
#define RETRY_NEVER (-1)

// How long to wait before the next try to join Wi-Fi. There's always a next
// try, so the device comes back by itself however long the router was off.
// failures: disconnections since the last successful connection, any value.
// Returns: milliseconds: 0 up to RETRY_WIFI_QUICK, then 5000 doubling to
// at most 60000.
uint32_t retry_wifi_delay_ms(unsigned failures);

// Whether something done now and then is due again.
// last_s: when it last succeeded, seconds on a clock that never goes back
// (such as time since start), or RETRY_NEVER. now_s: now, same clock.
// interval_s: seconds between times, at least 0.
// Returns: true if it's due.
bool retry_due(int64_t last_s, int64_t now_s, int64_t interval_s);
