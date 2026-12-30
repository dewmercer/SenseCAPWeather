// seeed_studio/shared/weather_core/net/wifi.h
// Purpose:
//   Wi-Fi: joining and staying on a network, and trying one out before saving it.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

// Except where noted, call these from one task at a time, and never from an
// event handler or the LVGL task: several of them wait.
//
// In all of them, ssid is a network's name, 1-32 bytes, and password 8-64
// bytes, or "" for an open network; both NUL-terminated and not NULL.

// How a device deals with a lost or unreachable network.
typedef struct {
    // true, for a device that's always on: try again ever less often
    // (net/retry.h), and end a wait early once the quick attempts have failed.
    // false, for one on battery that's only online for a moment: try again at
    // once every time, for as long as the caller waits.
    bool back_off;
    // Longest wait for a connection to end, ms.
    uint32_t leave_ms;
} wifi_options_t;

// Chooses how to deal with a lost network. Without it, {false, 3000}. Call
// before anything else here. options: copied. Returns: nothing (void).
void wifi_set_options(const wifi_options_t *options);

// Starts the TCP/IP stack, the event loop and the Wi-Fi driver, without joining
// anything. Must come before anything that uses the network: calls into a
// TCP/IP stack that was never started crash the device rather than fail. Does
// nothing if it's already been done. Takes no arguments. Returns: nothing
// (void); aborts on failure.
void wifi_init(void);

// Joins the saved network, and from then on rejoins it whenever it's lost,
// until wifi_leave(), wifi_stop() or wifi_forget(). Calls wifi_init().
// Takes no arguments. Returns: ESP_OK, or the driver's error; see wifi_wait().
esp_err_t wifi_start(void);

// Waits for the connection. timeout_ms: longest wait.
// Returns: true once connected; false after timeout_ms, or sooner with
// back_off. Attempts carry on either way.
bool wifi_wait(uint32_t timeout_ms);

// wifi_start(), then wifi_wait(). timeout_ms: longest wait. Returns: true once connected.
bool wifi_connect(uint32_t timeout_ms);

// Leaves the network and stops rejoining, also so that net/provisioning.h's
// pairing can drive the Wi-Fi itself. Takes no arguments. Returns: nothing (void).
void wifi_leave(void);

// Stays on the network that pairing joined and saved, undoing wifi_leave().
// Takes no arguments. Returns: nothing (void).
void wifi_keep(void);

// Joins a network without saving it. A network of the device's own stays on.
// Until the next start, Wi-Fi settings then stay in RAM unless a function here
// says it saves them. timeout_ms: longest wait.
// Returns: true if it joined; otherwise it has stopped trying.
bool wifi_try(const char *ssid, const char *password, uint32_t timeout_ms);

// Leaves the current network and saves one to join from the next start on.
// Returns: true if it was saved.
bool wifi_save(const char *ssid, const char *password);

// Tries to join a network, and saves it only if that works, so a mistyped
// password can't be left behind as if the device were set up.
// timeout_ms: longest wait. Returns: true if it joined and was saved; the device
// is then disconnected and should restart. If false, no network is saved, not
// even an earlier one.
bool wifi_try_and_save(const char *ssid, const char *password, uint32_t timeout_ms);

// Switches to another network and saves it. Goes back to the current one if it
// can't be joined, waiting up to timeout_ms again for that.
// timeout_ms: longest wait. Returns: true if it joined the new one.
bool wifi_switch(const char *ssid, const char *password, uint32_t timeout_ms);

// Erases the saved network. The caller should then restart the device. Doesn't
// wait, so it's safe on the LVGL task. Takes no arguments.
// Returns: ESP_OK, or the driver's error.
esp_err_t wifi_forget(void);

// Disconnects and switches the radio off. Takes no arguments. Returns: nothing (void).
void wifi_stop(void);

// The device's address. Safe on any task. Takes no arguments.
// Returns: IPv4 in network byte order, or 0 when not connected.
uint32_t wifi_address(void);

// Writes an address as text, e.g. "192.168.1.20", or "" for 0.
// address: as from wifi_address(). out: receives it. Returns: nothing (void).
void wifi_address_text(uint32_t address, char out[16]);

// The saved network's name. out: receives it, or "". Returns: nothing (void).
void wifi_ssid(char out[33]);
