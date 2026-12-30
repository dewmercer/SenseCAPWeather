// seeed_studio/shared/device_web/net/web_setup.h
// Purpose:
//   Sets the device up from a phone or computer's browser: its own Wi-Fi
//   network, the setup page on it, and trying out what was entered.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>

#include "esp_err.h"
#include "model/web_form.h"

// How long to keep the page up once web_setup_try() has succeeded, to say so, ms.
// It reloads every 4 s.
#define WEB_SETUP_DONE_MS 10000

// What to show on the device's screen, with QR codes for the first two and the page.
typedef struct {
    char network[33];                          // the network's name
    char password[SETUP_PASSWORD_LENGTH + 1];  // and password; neither needs escaping in a QR code
    char pin[WEB_PIN_DIGITS + 1];              // to sign in to the page
} web_setup_info_t;

// Looks for networks nearby, which takes a few seconds, then turns on the
// device's own and the setup page at http://SETUP_NETWORK_ADDRESS/. Needs
// wifi_init() and web_server_init(). A PIN the user had set is replaced, as
// setup is the way back in for someone who forgot theirs.
// name: the network's name; at most 32 characters. info: receives what to show.
// Returns: ESP_OK or the error, after which web_setup_stop() clears up.
esp_err_t web_setup_start(const char *name, web_setup_info_t *info);

// Tries out the details someone has sent, if any, and saves them if they work.
// Call it about twice a second. Takes up to a minute if there are some.
// save: saves the app's own part (web_app_t's setup); NULL if it has none.
// Returns: true once everything is saved: wait WEB_SETUP_DONE_MS, then restart.
bool web_setup_try(esp_err_t (*save)(void));

// Turns the page and the network off. Harmless if they aren't on. Takes no
// arguments. Returns: nothing (void).
void web_setup_stop(void);
