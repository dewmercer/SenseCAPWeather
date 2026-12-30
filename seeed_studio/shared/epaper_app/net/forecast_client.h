// seeed_studio/shared/epaper_app/net/forecast_client.h
// Purpose:
//   Fetches the forecast from the National Weather Service or Open-Meteo.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <time.h>

#include "format/forecast.h"

// The same choice of source as the phone apps: NWS first, then Open-Meteo where
// NWS has no forecast. If the user chose an Open-Meteo model, only that is used.
// user_agent: how the device introduces itself; NWS requires it.
// latitude, longitude: degrees. now: Unix seconds.
// model: Open-Meteo model id, or "" for automatic; must not be NULL.
// out: replaced only on success; must not be NULL.
// Returns: true if a forecast was read.
bool forecast_client_fetch(const char *user_agent, double latitude, double longitude, time_t now, const char *model,
                           forecast_t *out);
