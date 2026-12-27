// reterminal/main/ui/web_page.h
// Purpose:
//   Builds the HTML of the web settings page.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "model/web_form.h"

// Room for the largest page, bytes.
#define WEB_PAGE_MAX 16384

// What the page shows.
typedef struct {
    bool signed_in;            // false for just the PIN form
    bool secure;               // reached over HTTPS
    const char *address;       // the device's IP address
    const char *message;       // translated text for the top of the page, or NULL
    bool error;                // the message reports a problem
    const char *ssid;          // the current network's name
    const char *device_eui;    // the current station's EUI
    const char *api_id;        // the current SenseCAP Application ID
    web_settings_t settings;   // the current settings
} web_page_t;

// Builds the page in the current language. Every value is escaped.
// page: must be valid. out/size: receives it, NUL-terminated.
// Returns: its length, or 0 if it didn't fit.
size_t web_page_render(const web_page_t *page, char *out, size_t size);
