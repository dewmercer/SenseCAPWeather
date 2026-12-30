// seeed_studio/shared/device_web/net/web_server.h
// Purpose:
//   The web settings page's server, over HTTP and HTTPS.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "model/web_form.h"
#include "net/station_check.h"
#include "ui/html.h"

// Requests are answered on the servers' own tasks. Settings are saved there,
// and the main task picks up what it has to do about them with
// web_server_take_changes(). Every other function is for the main task only.

// What the user changed, as bits.
#define WEB_CHANGED_DISPLAY 0x01 // redraw: language, units or PIN; or reread the refresh intervals and page order
#define WEB_CHANGED_DATA 0x02    // fetch and redraw: forecast source or charts
#define WEB_CHANGED_WIFI 0x04    // join the network web_server_take_changes() returned
#define WEB_CHANGED_STATION 0x08 // restart, to start afresh with another station or key
#define WEB_CHANGED_LANGUAGE 0x10 // with WEB_CHANGED_DISPLAY: the language is what changed

// What differs between the displays. Its functions run on the servers' tasks,
// one request at a time during setup.
typedef struct {
    const char *licenses;  // the text of its THIRD_PARTY_LICENSES.txt
    html_part_t settings;  // writes the fields of its own settings, as they're saved now

    // Saves those fields from a posted form. body: as for web_form_value().
    // changes: receives WEB_CHANGED_ bits. outcome: may be given a translated
    // text to show instead of the usual one, not to be freed. Returns: true if saved.
    bool (*save_settings)(const char *body, unsigned *changes, const char **outcome);

    html_part_t setup;     // writes what else the setup page asks for; write is NULL if nothing
    // Reads and remembers those fields, right or wrong, to show again and to be
    // saved if the rest works. body: as above. Returns: NULL if they're right,
    // else the translated problem. NULL if there are none.
    const char *(*read_setup)(const char *body);
} web_app_t;

// A network to join.
typedef struct {
    char ssid[WEB_SSID_MAX + 1];
    char password[WEB_PASSWORD_MAX + 1]; // "" for an open network
} web_wifi_t;

// What the setup page asks for.
typedef struct {
    web_wifi_t wifi;
    sensecap_credentials_t station;
} web_setup_details_t;

// What became of the details from the setup page.
typedef enum {
    WEB_TRIED_NO_WIFI,     // couldn't join the network
    WEB_TRIED_REFUSED,     // SenseCAP didn't accept the station's details
    WEB_TRIED_UNREACHABLE, // couldn't reach SenseCAP
    WEB_TRIED_NOT_STORED,  // couldn't save them
    WEB_TRIED_SAVED,       // saved; the device is about to restart
} web_tried_t;

// Says what the pages are for. Call once, before any other function here.
// app: must stay valid. Returns: nothing (void).
void web_server_init(const web_app_t *app);

// Starts serving the setup page instead, over HTTP only: it's meant for the
// device's own network, whose password encrypts it. Stays on until
// web_server_stop(). address: the device's on that network. networks: those found nearby,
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

// Keeps a copy of what's on the screen, for the page to offer as an image.
// header/header_size: the start of a BMP file. pixels/size: the rest; always
// the same sizes. Returns: nothing (void); without memory there's just no image.
void web_server_set_screen(const uint8_t *header, size_t header_size, const uint8_t *pixels, size_t size);

// Stops both servers, ending setup if that's what was on, and signs everyone out. Safe to call when they're off.
// Takes no arguments. Returns: nothing (void).
void web_server_stop(void);

// Takes the changes made since the last call.
// wifi: receives the network if WEB_CHANGED_WIFI is returned.
// Returns: WEB_CHANGED_ bits, or 0.
unsigned web_server_take_changes(web_wifi_t *wifi);

// Remembers a network that couldn't be joined, to say so on the page.
// ssid: its name, or "" after success. Returns: nothing (void).
void web_server_set_wifi_failed(const char *ssid);
