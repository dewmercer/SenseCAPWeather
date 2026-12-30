// seeed_studio/shared/weather_core/net/wifi.h
// Purpose:
//   The Wi-Fi connection: joining the saved network and staying joined, and
//   trying out, saving and switching networks.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

// Except where noted, call these from one task at a time, and never from an
// event handler or a task that draws the screen: several of them wait.
//
// A network's ssid is 1-32 bytes, and its password 8-64 bytes, or "" for an
// open network. Both are NUL-terminated and never NULL.

// Starts the network stack and the Wi-Fi driver without joining anything.
// Call it before anything uses the network, as calls into a stack that was
// never started crash the device. Safe to call again.
// Takes no arguments. Returns: nothing (void); aborts on failure.
void wifi_init(void);

// Joins the saved network, if not already connected, and from then on rejoins
// it whenever it's lost, until wifi_stop() or wifi_leave(). net/retry.h has the timing.
// timeout_ms: longest wait. Returns: true once connected; false after
// timeout_ms, or sooner if the quick attempts have all failed. Attempts carry
// on either way. After wifi_leave(), use wifi_keep() instead.
bool wifi_connect(uint32_t timeout_ms);

// Leaves the network and stops rejoining. Also lets net/provisioning.h's
// pairing drive the Wi-Fi itself. Takes no arguments. Returns: nothing (void).
void wifi_leave(void);

// Stays joined to the network that pairing connected to and saved, undoing
// wifi_leave(). Takes no arguments. Returns: nothing (void).
void wifi_keep(void);

// Disconnects and switches the radio off. Takes no arguments. Returns: nothing (void).
void wifi_stop(void);

// Joins a network without saving it, for trying out details during setup. If
// the device has its own network on, that stays on.
// timeout_ms: longest wait. Returns: true if it joined; otherwise it has
// stopped trying.
bool wifi_try(const char *ssid, const char *password, uint32_t timeout_ms);

// Leaves the current network and saves one to join from the next restart on.
// Returns: true if it was saved.
bool wifi_save(const char *ssid, const char *password);

// Tries a network, and saves it only if that works, so a mistyped password
// can't be left behind as if the device were set up.
// timeout_ms: longest wait to join. Returns: true if it joined and was saved;
// the device is then disconnected and should restart. If false, no network is
// saved, not even an earlier one.
bool wifi_try_and_save(const char *ssid, const char *password, uint32_t timeout_ms);

// Switches to another network and saves it. Goes back to the current one if it
// can't be joined, waiting up to timeout_ms again for that.
// timeout_ms: longest wait to join. Returns: true if it joined the new one.
bool wifi_switch(const char *ssid, const char *password, uint32_t timeout_ms);

// Erases the saved network. The caller should then restart the device. Doesn't
// wait, so any task may call it.
// Takes no arguments. Returns: ESP_OK, or the driver's error.
esp_err_t wifi_forget(void);

// Called for each access point wifi_scan() finds, strongest first.
// context: as given to wifi_scan(). ssid: its name, "" if hidden; only valid
// during the call. Returns: nothing (void).
typedef void (*wifi_found_cb_t)(void *context, const char *ssid);

// Looks for nearby networks, for about 3 seconds. The radio must be on and not
// joining a network. The device's own network stays on, with short gaps.
// found: called for each, on this task, only if the scan worked. context: passed to it.
// Returns: true, or false if it couldn't scan.
bool wifi_scan(wifi_found_cb_t found, void *context);

// The device's address. Safe on any task. Takes no arguments.
// Returns: IPv4 in network byte order, or 0 when not connected.
uint32_t wifi_address(void);

// Writes an address as text, e.g. "192.168.1.20", or "" for 0.
// address: as from wifi_address(). out: receives it. Returns: nothing (void).
void wifi_address_text(uint32_t address, char out[16]);

// The current network's name. out: receives it, or "". Returns: nothing (void).
void wifi_ssid(char out[33]);
