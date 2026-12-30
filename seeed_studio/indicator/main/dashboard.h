// seeed_studio/indicator/main/dashboard.h
// Purpose:
//   Starts the dashboard and keeps it current.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include "storage/credentials_store.h"

// Shows the dashboard, then fetches everything on it now and every 5 minutes.
// Each refresh also brings every tile's 24-hour history up to date
// (net/history_cache.h), so opening a chart never waits, and samples the
// onboard sensors' own history (sensor/onboard_sensor_history.h).
//
// Call once, whether or not the network is up yet: the dashboard fills in once
// it is. Doesn't wait; restarts the device if there isn't the memory.
// credentials: the station's; copied. Returns: nothing (void).
void dashboard_start(const sensecap_credentials_t *credentials);
