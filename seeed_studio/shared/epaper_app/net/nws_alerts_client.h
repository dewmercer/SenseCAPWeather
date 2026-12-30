// seeed_studio/shared/epaper_app/net/nws_alerts_client.h
// Purpose:
//   Fetches the National Weather Service alerts in force.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <time.h>

#include "format/nws_alerts.h"

// user_agent: how the device introduces itself. latitude, longitude: degrees. now: Unix seconds.
// out: replaced only on success; must not be NULL.
// Returns: true on success. Outside the area NWS covers that's no alerts.
bool nws_alerts_client_fetch(const char *user_agent, double latitude, double longitude, time_t now, nws_alerts_t *out);
