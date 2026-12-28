// seeed_studio/indicator/main/net/wifi_link.h
// Purpose:
//   Interface to the Indicator's Wi-Fi connection: staying joined, and trying out a network before saving it.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

// Not used by the reTerminal, which has its own net/wifi.h. Except where
// noted, call these from one task at a time, and never from an event handler
// or the LVGL task: several of them wait.

// Starts the TCP/IP stack, the event loop and the Wi-Fi driver, without
// joining anything. Call once per start, before anything uses the network:
// calls into a TCP/IP stack that was never started crash the device rather
// than fail. Aborts if the driver can't start.
// Takes no arguments. Returns: nothing (void).
void wifi_link_init(void);

// Joins the saved network, and from then on rejoins it whenever it's lost,
// for as long as the device runs (net/retry.h has the timing).
// Takes no arguments. Returns: nothing (void); see wifi_link_wait().
void wifi_link_start(void);

// Waits for the connection.
// timeout_ms: longest wait, any value.
// Returns: true once connected; false after timeout_ms, or sooner if the
// quick attempts have all failed. Attempts carry on either way.
bool wifi_link_wait(uint32_t timeout_ms);

// Leaves the network and stops rejoining, so that net/provisioning.h's
// pairing can drive the Wi-Fi itself. Takes no arguments. Returns: nothing (void).
void wifi_link_release(void);

// Stays joined to the network that pairing connected to and saved, undoing
// wifi_link_release(). Takes no arguments. Returns: nothing (void).
void wifi_link_keep(void);

// Tries to join a network, and saves it only if that works, so a mistyped
// password can't be left behind as if the device were set up.
// ssid: its name, 1-32 bytes. password: 8-64 bytes, or empty for an open
// network. Both NUL-terminated and not NULL. timeout_ms: longest wait to join.
// Returns: true if it joined and was saved; the device is then disconnected
// and should restart. If false, no network is saved, not even an earlier one.
bool wifi_link_try_and_save(const char *ssid, const char *password, uint32_t timeout_ms);

// Erases the saved network. The caller should then restart the device. Doesn't
// wait, so it may be called from the LVGL task.
// Takes no arguments. Returns: ESP_OK, or the driver's error.
esp_err_t wifi_link_forget(void);
