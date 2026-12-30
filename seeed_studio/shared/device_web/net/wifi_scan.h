// seeed_studio/shared/device_web/net/wifi_scan.h
// Purpose:
//   Finds nearby Wi-Fi networks, for the setup page.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>

#include "model/web_form.h"

// Looks for nearby networks, for about 3 seconds. The radio must be on and not
// joining a network. The device's own network stays on, with short gaps.
// networks: receives them. Returns: true, or false, leaving networks alone, if it couldn't scan.
bool wifi_scan(web_networks_t *networks);
