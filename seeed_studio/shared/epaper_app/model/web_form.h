// seeed_studio/shared/epaper_app/model/web_form.h
// Purpose:
//   The rules behind the web settings page: reading its forms, checking what
//   was typed, and slowing down PIN guessing.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "format/i18n.h"
#include "model/charts.h"
#include "model/page_order.h"
#include "model/prefs.h"
#include "model/schedule.h"
#include "storage/credentials_store.h"

// Digits in the PIN.
#define WEB_PIN_DIGITS 4
// Longest network name and password, bytes without the NUL (802.11's limits).
#define WEB_SSID_MAX 32
#define WEB_PASSWORD_MAX 63
// Shortest WPA password, bytes.
#define WEB_PASSWORD_MIN 8
// Wrong PINs in a row before the first wait.
#define WEB_FREE_ATTEMPTS 5
// Characters in a SenseCAP device EUI.
#define WEB_EUI_LENGTH 16
// First and longest waits, seconds. Each further wrong PIN doubles the wait.
#define WEB_WAIT_FIRST_S 60
#define WEB_WAIT_LONGEST_S 3600

// Characters in the password of the device's own network.
#define SETUP_PASSWORD_LENGTH 10

// The settings one form changes together.
typedef struct {
    unit_preferences_t units;
    char model[24]; // Open-Meteo model id, or "" for automatic
    charts_t charts;
    refresh_t refresh;
    page_order_t pages;
    bool always_on; // stay awake as on USB power; offered only on the black-and-white kit
} web_settings_t;

// Reads one field of a posted form (application/x-www-form-urlencoded).
// body: NUL-terminated. key: the field. out/size: receives the decoded value.
// Returns: false, with out empty, if it's missing, too long or badly encoded.
bool web_form_value(const char *body, const char *key, char *out, size_t size);

// Reads the language form. body: as above. language: receives the language whose
// tag is in the field. Returns: false, leaving it alone, if there's none.
bool web_form_language(const char *body, i18n_lang_t *language);

// Reads the order of the pages, from fields page1 to page4 holding page_t values.
// body: as above. order: the current one, updated. Returns: false, leaving
// order alone, if a page is chosen twice, missing or not one that can be moved.
bool web_form_pages(const char *body, page_order_t *order);

// Reads the settings form, except for the order of the pages. Fields that are missing or not one of the choices
// keep their value. body: as above. settings: the current ones, updated.
// Returns: false, leaving settings alone, if no chart was chosen.
bool web_form_settings(const char *body, web_settings_t *settings);

// Most nearby networks offered.
#define WEB_NETWORKS_MAX 20

// Names of nearby networks, strongest first.
typedef struct {
    int count; // 0..WEB_NETWORKS_MAX
    char name[WEB_NETWORKS_MAX][WEB_SSID_MAX + 1];
} web_networks_t;

// Adds a network found by a scan. Hidden ones, ones already listed (several
// access points can share a name) and ones beyond the limit are left out.
// networks: the list. name: up to WEB_SSID_MAX bytes, or "" if hidden. Returns: nothing (void).
void web_networks_add(web_networks_t *networks, const char *name);

// web_networks_add() in the form that net/wifi.h's wifi_scan() calls.
// networks: a web_networks_t. name: as above. Returns: nothing (void).
void web_networks_found(void *networks, const char *name);

// Whether a network is in the list. Arguments: as above. Returns: true if so.
bool web_networks_has(const web_networks_t *networks, const char *name);

// Reads the setup form's network name: the one typed, or if there is none, the
// one picked from the list. body: as above. ssid: receives it, or "" if there's
// neither or it's too long. Returns: nothing (void).
void web_form_network(const char *body, char ssid[WEB_SSID_MAX + 1]);

// Reads the SenseCAP station form, ignoring spaces around each field. An empty
// API key keeps the current one. Only the form of the details is checked here;
// whether they're right is for SenseCAP to say.
// body: as above. station: the current details, updated.
// Returns: false, leaving station alone, unless the EUI is WEB_EUI_LENGTH
// hexadecimal digits and the other two are printable ASCII without spaces.
bool web_form_station(const char *body, sensecap_credentials_t *station);

// Whether text is a PIN: exactly WEB_PIN_DIGITS digits, 0-9.
// text: must not be NULL. Returns: true if so.
bool web_pin_valid(const char *text);

// Whether a network name and password could work. ssid: 1-32 bytes.
// password: 8-63 bytes, or "" for an open network. Returns: true if so.
bool web_wifi_valid(const char *ssid, const char *password);

// How long to refuse PINs after a wrong one.
// failures: wrong PINs in a row, this one included. Returns: seconds, or 0.
long web_pin_wait_s(unsigned failures);
