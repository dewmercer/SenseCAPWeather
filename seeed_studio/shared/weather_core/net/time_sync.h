// seeed_studio/shared/weather_core/net/time_sync.h
// Purpose:
//   Sets the clock from the internet and keeps it right.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>

// Sets the clock over NTP. Waits up to 10 s for the first answer since the
// device started or woke; after that the clock is put right every hour by
// itself, and calling this again costs nothing. If there's no answer, it goes
// on asking in the background. Needs Wi-Fi. Without the right time, SenseCAP
// refuses requests for history.
// Takes no arguments. Returns: true if the clock is usable, even if it's the
// one kept through deep sleep.
bool time_sync(void);
