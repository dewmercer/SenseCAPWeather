// seeed_studio/shared/epaper_app/net/setup_network.h
// Purpose:
//   The device's own Wi-Fi network, for setting it up without the phone app.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include "esp_err.h"

// The device's address on its network. Unlikely to clash with a home network's,
// which matters while it's on both.
#define SETUP_NETWORK_ADDRESS "192.168.71.1"

// Turns the network on beside the Wi-Fi already started, and answers DNS on it.
// Call again if something has switched the network off. It lasts until the
// device restarts. Network settings aren't saved to flash from here on.
// ssid: 1-31 bytes. password: 8-63 bytes. Returns: ESP_OK or the error.
esp_err_t setup_network_start(const char *ssid, const char *password);
