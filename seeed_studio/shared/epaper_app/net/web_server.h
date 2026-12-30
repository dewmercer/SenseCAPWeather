// seeed_studio/shared/epaper_app/net/web_server.h
// Purpose:
//   The web settings page's server, over HTTP and HTTPS.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "board/board.h"
#include "model/web_form.h"
#include "net/station_check.h"

// Requests are answered on the servers' own tasks. Settings are saved there,
// and the main task picks up what it has to do about them with
// web_server_take_changes(). Every other function is for the main task only.

// What the user changed, as bits.
#define WEB_CHANGED_DISPLAY 0x01 // redraw: language, units or PIN; or reread the refresh intervals and page order
#define WEB_CHANGED_DATA 0x02    // fetch and redraw: forecast source or charts
#define WEB_CHANGED_WIFI 0x04    // join the network web_server_take_changes() returned
#define WEB_CHANGED_STATION 0x08 // restart, to start afresh with another station or key

// A network to join.
typedef struct {
    char ssid[WEB_SSID_MAX + 1];
    char password[WEB_PASSWORD_MAX + 1]; // "" for an open network
} web_wifi_t;

// What the setup page asks for.
typedef struct {
    web_wifi_t wifi;
    sensecap_credentials_t station;
    page_order_t pages;
} web_setup_details_t;

// What became of the details from the setup page.
typedef enum {
    WEB_TRIED_NO_WIFI,     // couldn't join the network
    WEB_TRIED_REFUSED,     // SenseCAP didn't accept the station's details
    WEB_TRIED_UNREACHABLE, // couldn't reach SenseCAP
    WEB_TRIED_NOT_STORED,  // couldn't save them
    WEB_TRIED_SAVED,       // saved; the device is about to restart
} web_tried_t;

// Says which device the pages are for. Call once, before any other function here.
// board: must stay valid. Returns: nothing (void).
void web_server_init(const board_t *board);

// Starts serving the setup page instead, over HTTP only: it's meant for the
// device's own network, whose password encrypts it. Stays on until the device
// restarts. address: the device's on that network. networks: those found nearby,
// which the page can look for again. Returns: ESP_OK or the error.
esp_err_t web_server_start_setup(const char *address, const web_networks_t *networks);

// Takes the details once someone has sent the setup form. The page then says
// they're being tried, until web_server_setup_tried().
// details: receives them. Returns: false, leaving details alone, if there are none.
bool web_server_take_setup(web_setup_details_t *details);

// Tells the setup page what became of the details. Returns: nothing (void).
void web_server_setup_tried(web_tried_t tried);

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
