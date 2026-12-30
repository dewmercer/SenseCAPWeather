// seeed_studio/shared/weather_core/net/time_sync.h
// Purpose:
//   Sets the clock over NTP.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <time.h>

// 2025-01-01 UTC, Unix seconds. An earlier clock has never been set.
#define TIME_SYNC_EARLIEST ((time_t)1735689600)

// Starts setting the clock from pool.ntp.org, if that hasn't been done since the
// device started, and waits up to 10 s for the first answer. After that the
// clock is set again every hour by itself. Needs Wi-Fi, and must come before
// anything that asks a server for a period of time. Call from one task.
// Takes no arguments. Returns: true if the clock is usable, even if there was
// no answer and it's the one kept through deep sleep.
bool time_sync(void);
