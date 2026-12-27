// reterminal/main/net/wifi.h
// Purpose:
//   Joining the saved Wi-Fi network and setting the clock.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stdint.h>

// Starts the network stack and the Wi-Fi driver without connecting. Safe to
// call again. Takes no arguments. Returns: nothing (void); aborts on failure.
void wifi_init(void);

// Joins the network saved at pairing, if not already connected. Afterwards the
// link is restored by itself whenever it drops, until wifi_stop().
// timeout_ms: longest wait. Returns: true once connected.
bool wifi_connect(uint32_t timeout_ms);

// Disconnects and switches the radio off. Takes no arguments. Returns: nothing (void).
void wifi_stop(void);

// Sets the clock over NTP; waits up to 10 s the first time after a wake. While
// awake, the clock then keeps itself right. Needs Wi-Fi. Takes no arguments.
// Returns: true if the clock is usable, even if it's the one kept through sleep.
bool wifi_sync_time(void);
