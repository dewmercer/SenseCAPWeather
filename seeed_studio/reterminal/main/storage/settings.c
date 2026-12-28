// seeed_studio/reterminal/main/storage/settings.c
// Purpose:
//   Implementation of storage/settings.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "storage/settings.h"

#include <stdio.h>
#include <string.h>

#include "format/unit_preferences.h"
#include "esp_random.h"
#include "nvs.h"
#include "storage/tile_order_store.h"
#include "storage/wind_arrow_store.h"

// NVS namespace for settings the shared stores don't cover.
#define NVS_NAMESPACE "reterminal"
// NVS key of the forecast model id, a string.
#define KEY_MODEL "model"
// NVS key of the chosen charts, a string for charts_parse().
#define KEY_CHARTS "charts"
// NVS key of the refresh intervals, a string: minutes on battery, a comma, minutes on USB.
#define KEY_REFRESH "refresh"
// NVS key of the pages' order, a string for page_order_parse().
#define KEY_PAGES "pages"
// NVS key of "Always on": "1" to stay awake as on USB power, else "0".
#define KEY_ALWAYS_ON "always_on"
// NVS keys of the PIN: one the device made up, and the user's own, which wins. Strings.
#define KEY_PIN "pin"
#define KEY_OWN_PIN "own_pin"
// NVS key of the setup network's password, a string.
#define KEY_SETUP_PASSWORD "setup_password"

// Saves a string. key: one of the keys above. value: the string, or NULL to
// remove it. Returns: ESP_OK or the NVS error.
static esp_err_t save(const char *key, const char *value)
{
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) return err;
    err = value != NULL ? nvs_set_str(handle, key, value) : nvs_erase_key(handle, key);
    if (value == NULL && err == ESP_ERR_NVS_NOT_FOUND) err = ESP_OK;
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);
    return err;
}

// Reads a string. key: one of the keys above. out/size: receives it, or "" if
// there is none. Returns: true if there was one.
static bool load(const char *key, char *out, size_t size)
{
    nvs_handle_t handle;
    bool found = false;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle) == ESP_OK) {
        found = nvs_get_str(handle, key, out, &size) == ESP_OK;
        nvs_close(handle);
    }
    if (!found) out[0] = '\0';
    return found;
}

// See settings.h.
esp_err_t settings_apply(const prefs_t *prefs)
{
    // The tile IDs, split out of the message. Only the pairing callback comes
    // here, so static is safe and spares the Bluetooth task's stack.
    static char ids[TILE_ORDER_MAX_IDS][SENSECAP_MEASUREMENT_ID_MAX];
    static const char *pointers[TILE_ORDER_MAX_IDS];

    unit_preferences_set(&prefs->units);
    esp_err_t first = tile_order_reset(), err;
    size_t count = 0;
    const char *cursor = prefs->tile_order;
    while (count < TILE_ORDER_MAX_IDS && prefs_next_id(&cursor, ids[count], sizeof(ids[count]))) {
        pointers[count] = ids[count];
        count++;
    }
    if (count > 0 && (err = tile_order_save_displayed(pointers, count)) != ESP_OK && first == ESP_OK) first = err;
    cursor = prefs->hidden;
    while (prefs_next_id(&cursor, ids[0], sizeof(ids[0]))) {
        if ((err = tile_order_set_hidden(ids[0], true)) != ESP_OK && first == ESP_OK) first = err;
    }
    if ((err = wind_arrow_store_set(prefs->wind_arrows)) != ESP_OK && first == ESP_OK) first = err;
    if ((err = settings_save_forecast_model(prefs->forecast_model)) != ESP_OK && first == ESP_OK) first = err;
    return first;
}

// See settings.h.
void settings_forecast_model(char *out, size_t size)
{
    load(KEY_MODEL, out, size);
}

// See settings.h.
esp_err_t settings_save_forecast_model(const char *model)
{
    return save(KEY_MODEL, model);
}

// See settings.h.
void settings_charts(charts_t *out)
{
    char text[CHARTS_TEXT_MAX];
    load(KEY_CHARTS, text, sizeof(text));
    *out = charts_parse(text);
    if (out->count == 0) *out = charts_default();
}

// See settings.h.
esp_err_t settings_save_charts(const charts_t *charts)
{
    char text[CHARTS_TEXT_MAX];
    charts_format(charts, text);
    return save(KEY_CHARTS, text);
}

// See settings.h.
void settings_refresh(refresh_t *out)
{
    char text[16];
    unsigned battery = 0, usb = 0;
    load(KEY_REFRESH, text, sizeof(text));
    sscanf(text, "%u,%u", &battery, &usb);
    out->battery = schedule_refresh_valid((long)battery) ? (uint16_t)battery : SCHEDULE_REFRESH_DEFAULT_MIN;
    out->usb = schedule_refresh_valid((long)usb) ? (uint16_t)usb : SCHEDULE_REFRESH_DEFAULT_MIN;
}

// See settings.h.
esp_err_t settings_save_refresh(const refresh_t *refresh)
{
    char text[16];
    snprintf(text, sizeof(text), "%u,%u", refresh->battery, refresh->usb);
    return save(KEY_REFRESH, text);
}

// See settings.h.
bool settings_always_on(void)
{
    char text[2];
    return load(KEY_ALWAYS_ON, text, sizeof(text)) && text[0] == '1';
}

// See settings.h.
esp_err_t settings_save_always_on(bool on)
{
    return save(KEY_ALWAYS_ON, on ? "1" : "0");
}

// See settings.h.
void settings_page_order(page_order_t *out)
{
    char text[PAGE_ORDER_COUNT + 1];
    load(KEY_PAGES, text, sizeof(text));
    *out = page_order_parse(text);
}

// See settings.h.
esp_err_t settings_save_page_order(const page_order_t *order)
{
    char text[PAGE_ORDER_COUNT + 1];
    page_order_format(order, text);
    return save(KEY_PAGES, text);
}

// See settings.h.
esp_err_t settings_pin(char out[WEB_PIN_DIGITS + 1], bool *own)
{
    *own = load(KEY_OWN_PIN, out, WEB_PIN_DIGITS + 1) && web_pin_valid(out);
    if (*own || (load(KEY_PIN, out, WEB_PIN_DIGITS + 1) && web_pin_valid(out))) return ESP_OK;
    for (int i = 0; i < WEB_PIN_DIGITS; i++) out[i] = (char)('0' + esp_random() % 10);
    out[WEB_PIN_DIGITS] = '\0';
    return save(KEY_PIN, out);
}

// See settings.h.
esp_err_t settings_save_pin(const char *pin)
{
    return save(KEY_OWN_PIN, pin);
}

// See settings.h.
esp_err_t settings_reset_pin(void)
{
    const esp_err_t own = save(KEY_OWN_PIN, NULL), made_up = save(KEY_PIN, NULL);
    return own != ESP_OK ? own : made_up;
}

// See settings.h.
esp_err_t settings_setup_password(char out[SETUP_PASSWORD_LENGTH + 1])
{
    // Without 0, 1, i, l and o, which are easily mistaken for each other.
    static const char CHARACTERS[] = "abcdefghjkmnpqrstuvwxyz23456789";
    if (load(KEY_SETUP_PASSWORD, out, SETUP_PASSWORD_LENGTH + 1) && strlen(out) == SETUP_PASSWORD_LENGTH) return ESP_OK;
    for (int i = 0; i < SETUP_PASSWORD_LENGTH; i++) out[i] = CHARACTERS[esp_random() % (sizeof(CHARACTERS) - 1)];
    out[SETUP_PASSWORD_LENGTH] = '\0';
    return save(KEY_SETUP_PASSWORD, out);
}
