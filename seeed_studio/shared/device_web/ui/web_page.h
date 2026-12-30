// seeed_studio/shared/device_web/ui/web_page.h
// Purpose:
//   Builds the HTML of the web settings page.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "model/web_form.h"
#include "ui/html.h"

// Room for the largest page, bytes.
#define WEB_PAGE_MAX 16384

// The setup page's progress.
typedef enum {
    WEB_SETUP_OFF = 0, // not the setup page but the settings page
    WEB_SETUP_ASK,     // asks for the details
    WEB_SETUP_WORKING, // is trying them out; the page reloads itself
    WEB_SETUP_DONE,    // saved them; nothing left to fill in
} web_setup_t;

// What the page shows.
typedef struct {
    bool signed_in;            // false for just the PIN form
    bool secure;               // reached over HTTPS
    const char *address;       // the device's IP address
    const char *message;       // translated text for the top of the page, or NULL
    bool error;                // the message reports a problem
    const char *ssid;          // the current network's name; setup: the one typed or picked, or ""
    const char *device_eui;    // the current station's EUI
    const char *api_id;        // the current SenseCAP Application ID
    web_setup_t setup;         // whether it's the setup page, reached over the device's own network
    bool has_key;              // setup: there's an API key already, so the field may stay empty
    const web_networks_t *networks; // setup: nearby networks, or NULL
    const char *password;      // setup: Wi-Fi password just typed, to correct, or ""
    const char *api_key;       // setup: API key just typed, to correct, or ""
    html_part_t setup_part;    // setup: what else the form asks for, if anything
    html_part_t settings;      // the display's own settings; not used by setup
    bool picture;              // there's a picture of the screen to offer
} web_page_t;

// Builds the page in the current language. Every value is escaped.
// page: must be valid. out/size: receives it, NUL-terminated.
// Returns: its length, or 0 if it didn't fit.
size_t web_page_render(const web_page_t *page, char *out, size_t size);
