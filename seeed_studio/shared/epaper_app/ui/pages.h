// seeed_studio/shared/epaper_app/ui/pages.h
// Purpose:
//   The five pages and the full-screen notices. A small screen (ui/small_pages.h)
//   has four pages, drawn by the same functions.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#include "model/board_profile.h"
#include "model/snapshot.h"

// The pages, in button order unless the user chose another (model/page_order.h).
// Saved by number, so keep these; About stays last.
typedef enum {
    PAGE_DASHBOARD = 0,
    PAGE_FORECAST,
    PAGE_CHARTS,
    PAGE_STATION,
    PAGE_ABOUT,
    PAGE_COUNT, // number of pages; not a page
} page_t;

// A page's title in the current language. page: below PAGE_COUNT. Returns: that; not to be freed.
const char *pages_title(page_t page);

// State of the device itself, as opposed to the station's.
typedef struct {
    const board_profile_t *profile;      // which device it is; must be valid
    int position;                        // where the page comes in the user's order, from 0
    time_t now;                          // Unix seconds
    int battery_percent;                 // 0-100, or -1 if unknown
    bool usb;                            // on USB power, or set to behave so
    bool always_on;                      // set to behave so, so the battery is still shown
    wind_arrow_convention_t wind_arrows; // which way wind arrows point
    const char *version;                 // the firmware's version, e.g. "1.4.0"
    const char *address;                 // IP address the web settings page is at, or "" if it's off
    const char *pin;                     // PIN to show for it, or "" if the user set their own
    int64_t web_until;                   // when it goes off, Unix seconds, or 0 if it stays on
} page_context_t;

// Draws a page into gfx's current buffer. Uses the current language and units.
// page: below PAGE_COUNT. s: the data; tolerates every kind of missing value.
// c: device state. Returns: nothing (void).
void pages_draw(page_t page, const snapshot_t *s, const page_context_t *c);

// Draws a full-screen notice: a heading and a paragraph, both already translated.
// Returns: nothing (void).
void pages_draw_notice(const char *heading, const char *text);

// What the setup screen shows.
typedef struct {
    const char *heading;  // the profile's set_up
    const char *network;  // the device's own network: letters, digits and hyphens
    const char *password; // its password: letters and digits
    const char *address;  // the device's address on it
    const char *pin;      // the setup page's PIN
    const char *device;   // the name the phone apps list
} setup_context_t;

// Draws the setup screen, with QR codes for the network and the setup page.
// c: must be valid. Returns: nothing (void).
void pages_draw_setup(const setup_context_t *c);

// The pages' own drawing functions, called by pages_draw() below the header.
// top: first free y. s, c: as above. Return: nothing (void).
void page_dashboard_draw(int top, const snapshot_t *s, const page_context_t *c);
void page_forecast_draw(int top, const snapshot_t *s, const page_context_t *c);
void page_charts_draw(int top, const snapshot_t *s, const page_context_t *c);
void page_station_draw(int top, const snapshot_t *s, const page_context_t *c);
void page_about_draw(int top, const snapshot_t *s, const page_context_t *c);
