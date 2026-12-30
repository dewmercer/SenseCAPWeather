// seeed_studio/shared/epaper_app/model/web_form.c
// Purpose:
//   Implementation of model/web_form.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "model/web_form.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The value of a hexadecimal digit. c: any character. Returns: 0-15, or -1.
static int hex(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// See web_form.h.
bool web_form_value(const char *body, const char *key, char *out, size_t size)
{
    const size_t key_length = strlen(key);
    out[0] = '\0';
    while (strncmp(body, key, key_length) != 0 || body[key_length] != '=') {
        body = strchr(body, '&');
        if (body == NULL) return false;
        body++;
    }
    size_t length = 0;
    for (const char *p = body + key_length + 1; *p != '\0' && *p != '&'; p++) {
        char c = *p == '+' ? ' ' : *p;
        if (*p == '%') {
            const int high = hex(p[1]), low = high < 0 ? -1 : hex(p[2]);
            c = (char)(high * 16 + low);
            if (low < 0 || c == '\0') length = size; // refused below
            else p += 2;
        }
        if (length + 1 >= size) {
            out[0] = '\0';
            return false;
        }
        out[length++] = c;
    }
    out[length] = '\0';
    return true;
}

// Reads a field that must be one of a list of names.
// body, key: as in web_form_value(). names/count: the list. fallback: result
// if it's missing or not in the list. Returns: an index into names, or fallback.
static int choice(const char *body, const char *key, const char *const *names, int count, int fallback)
{
    char value[32];
    if (!web_form_value(body, key, value, sizeof(value))) return fallback;
    for (int i = 0; i < count; i++) {
        if (strcmp(value, names[i]) == 0) return i;
    }
    return fallback;
}

// Reads a refresh interval. body, key: as in web_form_value(). minutes: the
// current one, replaced if the field holds one on offer. Returns: nothing (void).
static void refresh_choice(const char *body, const char *key, uint16_t *minutes)
{
    char value[8];
    if (!web_form_value(body, key, value, sizeof(value))) return;
    const long chosen = strtol(value, NULL, 10);
    if (schedule_refresh_valid(chosen)) *minutes = (uint16_t)chosen;
}

// See web_form.h.
bool web_form_language(const char *body, i18n_lang_t *language)
{
    char tag[8];
    if (!web_form_value(body, "language", tag, sizeof(tag))) return false;
    // Unknown tags become English, so check that it's the tag of what was found.
    const i18n_lang_t found = i18n_lang_from_tag(tag);
    if (strcmp(tag, i18n_lang_tag(found)) != 0) return false;
    *language = found;
    return true;
}

// See web_form.h.
bool web_form_pages(const char *body, page_order_t *order)
{
    page_order_t chosen;
    char key[8], value[2];
    for (int i = 0; i < PAGE_ORDER_COUNT; i++) {
        snprintf(key, sizeof(key), "page%d", i + 1);
        if (!web_form_value(body, key, value, sizeof(value))) return false;
        chosen.page[i] = (uint8_t)(value[0] - '0'); // page_order_valid() checks it
    }
    if (!page_order_valid(&chosen)) return false;
    *order = chosen;
    return true;
}

// See web_form.h.
bool web_form_settings(const char *body, web_settings_t *settings)
{
    char ids[CHARTS_TEXT_MAX + 1] = "", key[8], value[32];
    for (int i = 0; i < CHARTS_MAX; i++) {
        snprintf(key, sizeof(key), "chart%d", i + 1);
        if (!web_form_value(body, key, value, 5) || value[0] == '\0') continue;
        strcat(ids, value);
        strcat(ids, ",");
    }
    const charts_t charts = charts_parse(ids);
    if (charts.count == 0) return false;
    settings->charts = charts;

    unit_preferences_t *u = &settings->units;
    u->temperature = (unit_temperature_t)choice(body, "temperature", PREFS_TEMPERATURE, PREFS_TEMPERATURE_COUNT, (int)u->temperature);
    u->pressure = (unit_pressure_t)choice(body, "pressure", PREFS_PRESSURE, PREFS_PRESSURE_COUNT, (int)u->pressure);
    u->speed = (unit_speed_t)choice(body, "speed", PREFS_SPEED, PREFS_SPEED_COUNT, (int)u->speed);
    u->rain = (unit_rain_t)choice(body, "rain", PREFS_RAIN, PREFS_RAIN_COUNT, (int)u->rain);
    refresh_choice(body, "refresh_battery", &settings->refresh.battery);
    refresh_choice(body, "refresh_usb", &settings->refresh.usb);
    if (web_form_value(body, "always_on", value, sizeof(value)) && (value[0] == '0' || value[0] == '1') && value[1] == '\0') {
        settings->always_on = value[0] == '1';
    }
    const int model = choice(body, "model", PREFS_MODELS, PREFS_MODEL_COUNT, -1);
    if (model >= 0) strcpy(settings->model, PREFS_MODELS[model]);
    else if (web_form_value(body, "model", value, sizeof(value)) && value[0] == '\0') settings->model[0] = '\0';
    return true;
}

// Reads a field that can't contain spaces, dropping any around it.
// body, key: as in web_form_value(). out/size: receives it.
// Returns: false if it's missing, too long, or has anything but printable ASCII in it.
static bool word(const char *body, const char *key, char *out, size_t size)
{
    if (!web_form_value(body, key, out, size)) return false;
    static const char SPACES[] = " \t\r\n";
    memmove(out, out + strspn(out, SPACES), strlen(out + strspn(out, SPACES)) + 1);
    size_t length = strlen(out);
    while (length > 0 && strchr(SPACES, out[length - 1]) != NULL) out[--length] = '\0';
    for (const char *p = out; *p != '\0'; p++) {
        if (*p <= ' ' || *p > '~') return false;
    }
    return true;
}

// See web_form.h.
void web_networks_found(void *networks, const char *name)
{
    web_networks_add(networks, name);
}

// See web_form.h.
bool web_networks_has(const web_networks_t *networks, const char *name)
{
    for (int i = 0; i < networks->count; i++) {
        if (strcmp(networks->name[i], name) == 0) return true;
    }
    return false;
}

// See web_form.h.
void web_networks_add(web_networks_t *networks, const char *name)
{
    if (name[0] == '\0' || strlen(name) > WEB_SSID_MAX || networks->count >= WEB_NETWORKS_MAX || web_networks_has(networks, name)) return;
    strcpy(networks->name[networks->count++], name);
}

// See web_form.h.
void web_form_network(const char *body, char ssid[WEB_SSID_MAX + 1])
{
    char typed[3 * WEB_SSID_MAX]; // room to tell "too long" from "left empty"
    if (web_form_value(body, "ssid", typed, sizeof(typed)) && typed[0] == '\0') {
        web_form_value(body, "network", ssid, WEB_SSID_MAX + 1);
    } else {
        web_form_value(body, "ssid", ssid, WEB_SSID_MAX + 1);
    }
}

// See web_form.h.
bool web_form_station(const char *body, sensecap_credentials_t *station)
{
    sensecap_credentials_t typed;
    if (!word(body, "eui", typed.device_eui, sizeof(typed.device_eui)) || !word(body, "app_id", typed.api_id, sizeof(typed.api_id)) ||
        !word(body, "api_key", typed.api_key, sizeof(typed.api_key))) {
        return false;
    }
    if (strlen(typed.device_eui) != WEB_EUI_LENGTH) return false;
    for (char *p = typed.device_eui; *p != '\0'; p++) {
        if (hex(*p) < 0) return false;
        if (*p >= 'a') *p = (char)(*p - 'a' + 'A');
    }
    // A colon would end the ID early in the request's Authorization header.
    if (typed.api_id[0] == '\0' || strchr(typed.api_id, ':') != NULL) return false;
    if (typed.api_key[0] == '\0') strcpy(typed.api_key, station->api_key);
    if (typed.api_key[0] == '\0') return false;
    *station = typed;
    return true;
}

// See web_form.h.
bool web_pin_valid(const char *text)
{
    return strlen(text) == WEB_PIN_DIGITS && strspn(text, "0123456789") == WEB_PIN_DIGITS;
}

// See web_form.h.
bool web_wifi_valid(const char *ssid, const char *password)
{
    const size_t name = strlen(ssid), length = strlen(password);
    return name >= 1 && name <= WEB_SSID_MAX && (length == 0 || (length >= WEB_PASSWORD_MIN && length <= WEB_PASSWORD_MAX));
}

// See web_form.h.
long web_pin_wait_s(unsigned failures)
{
    if (failures < WEB_FREE_ATTEMPTS) return 0;
    long wait = WEB_WAIT_FIRST_S;
    for (unsigned i = WEB_FREE_ATTEMPTS; i < failures && wait < WEB_WAIT_LONGEST_S; i++) wait *= 2;
    return wait < WEB_WAIT_LONGEST_S ? wait : WEB_WAIT_LONGEST_S;
}
