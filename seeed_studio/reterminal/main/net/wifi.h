// seeed_studio/reterminal/main/net/wifi.h
// Purpose:
//   Joining the saved Wi-Fi network and setting the clock.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "model/web_form.h"

// Starts the network stack and the Wi-Fi driver without connecting. Safe to
// call again. Takes no arguments. Returns: nothing (void); aborts on failure.
void wifi_init(void);

// Joins the network saved at pairing, if not already connected. Afterwards the
// link is restored by itself whenever it drops, until wifi_stop().
// timeout_ms: longest wait. Returns: true once connected.
bool wifi_connect(uint32_t timeout_ms);

// Switches to another network and saves it. Goes back to the current one if it
// can't be joined, waiting up to timeout_ms again for that.
// ssid: 1-32 bytes. password: 8-63 bytes, or "" for an open network.
// timeout_ms: longest wait to join. Returns: true if it joined the new one.
bool wifi_switch(const char *ssid, const char *password, uint32_t timeout_ms);

// Looks for nearby networks, for about 3 seconds. The radio must be on and not
// joining a network. The device's own network stays on, with short gaps.
// networks: receives them. Returns: true, or false, leaving networks alone, if it couldn't scan.
bool wifi_scan(web_networks_t *networks);

// Joins a network without saving it, for trying out details during setup. The
// device's own network stays on. Arguments: as for wifi_switch().
// Returns: true if it joined; otherwise it has stopped trying.
bool wifi_try(const char *ssid, const char *password, uint32_t timeout_ms);

// Leaves the network wifi_try() joined. Takes no arguments. Returns: nothing (void).
void wifi_leave(void);

// Leaves the current network and saves one to join from the next restart on.
// ssid, password: as for wifi_switch(). Returns: true if it was saved.
bool wifi_save(const char *ssid, const char *password);

// The device's address. Safe on any task. Takes no arguments.
// Returns: IPv4 in network byte order, or 0 when not connected.
uint32_t wifi_address(void);

// Writes an address as text, e.g. "192.168.1.20", or "" for 0.
// address: as from wifi_address(). out: receives it. Returns: nothing (void).
void wifi_address_text(uint32_t address, char out[16]);

// The saved network's name. out: receives it, or "". Returns: nothing (void).
void wifi_ssid(char out[33]);

// Disconnects and switches the radio off. Takes no arguments. Returns: nothing (void).
void wifi_stop(void);

// Sets the clock over NTP; waits up to 10 s the first time after a wake. While
// awake, the clock then keeps itself right. Needs Wi-Fi. Takes no arguments.
// Returns: true if the clock is usable, even if it's the one kept through sleep.
bool wifi_sync_time(void);
