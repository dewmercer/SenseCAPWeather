// reterminal/main/net/web_server.h
// Purpose:
//   The web settings page's server, over HTTP and HTTPS.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "model/web_form.h"

// Requests are answered on the servers' own tasks. Settings are saved there,
// and the main task picks up what it has to do about them with
// web_server_take_changes(). Every other function is for the main task only.

// What the user changed, as bits.
#define WEB_CHANGED_DISPLAY 0x01 // redraw: units or PIN; or reread the refresh intervals
#define WEB_CHANGED_DATA 0x02    // fetch and redraw: forecast source or charts
#define WEB_CHANGED_WIFI 0x04    // join the network web_server_take_changes() returned
#define WEB_CHANGED_STATION 0x08 // restart, to start afresh with another station or key

// A network to join.
typedef struct {
    char ssid[WEB_SSID_MAX + 1];
    char password[WEB_PASSWORD_MAX + 1]; // "" for an open network
} web_wifi_t;

// Keeps the servers running for the device's current address: starts them once
// it has one, and restarts HTTPS with a new certificate when the address
// changes or the certificate is about to expire. Cheap when there's nothing to
// do, so call it often. HTTPS waits until the clock has been set.
// Takes no arguments. Returns: nothing (void); failures are logged and retried.
void web_server_service(void);

// Keeps a copy of what's on the panel, for the page to offer as an image.
// picture: GFX_BYTES bytes. Returns: nothing (void); without memory there's just no image.
void web_server_set_screen(const uint8_t *picture);

// Stops both servers and signs everyone out. Safe to call when they're off.
// Takes no arguments. Returns: nothing (void).
void web_server_stop(void);

// Takes the changes made since the last call.
// wifi: receives the network if WEB_CHANGED_WIFI is returned.
// Returns: WEB_CHANGED_ bits, or 0.
unsigned web_server_take_changes(web_wifi_t *wifi);

// Remembers a network that couldn't be joined, to say so on the page.
// ssid: its name, or "" after success. Returns: nothing (void).
void web_server_set_wifi_failed(const char *ssid);
