// seeed_studio/shared/device_web/storage/web_access.c
// Purpose:
//   Implementation of storage/web_access.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "storage/web_access.h"

#include <string.h>

#include "esp_random.h"
#include "storage/nvs_util.h"

// NVS namespace. Named for the first display that had a web page; the name must
// stay, or devices would lose what they've saved.
#define NVS_NAMESPACE "reterminal"
// NVS keys of the PIN: one the device made up, and the user's own, which wins. Strings.
#define KEY_PIN "pin"
#define KEY_OWN_PIN "own_pin"
// NVS key of the setup network's password, a string.
#define KEY_SETUP_PASSWORD "setup_password"

// Saves a string. key: one of the keys above. value: the string, or NULL to
// remove it. Returns: ESP_OK or the NVS error.
static esp_err_t save(const char *key, const char *value)
{
    return nvs_util_set_str(NVS_NAMESPACE, key, value);
}

// Reads a string. key: one of the keys above. out/size: receives it, or "" if
// there is none. Returns: true if there was one.
static bool load(const char *key, char *out, size_t size)
{
    return nvs_util_get_str(NVS_NAMESPACE, key, out, size) == ESP_OK;
}

// See web_access.h.
esp_err_t web_access_pin(char out[WEB_PIN_DIGITS + 1], bool *own)
{
    *own = load(KEY_OWN_PIN, out, WEB_PIN_DIGITS + 1) && web_pin_valid(out);
    if (*own || (load(KEY_PIN, out, WEB_PIN_DIGITS + 1) && web_pin_valid(out))) return ESP_OK;
    for (int i = 0; i < WEB_PIN_DIGITS; i++) out[i] = (char)('0' + esp_random() % 10);
    out[WEB_PIN_DIGITS] = '\0';
    return save(KEY_PIN, out);
}

// See web_access.h.
esp_err_t web_access_save_pin(const char *pin)
{
    return save(KEY_OWN_PIN, pin);
}

// See web_access.h.
esp_err_t web_access_reset_pin(void)
{
    const esp_err_t own = save(KEY_OWN_PIN, NULL), made_up = save(KEY_PIN, NULL);
    return own != ESP_OK ? own : made_up;
}

// See web_access.h.
esp_err_t web_access_setup_password(char out[SETUP_PASSWORD_LENGTH + 1])
{
    // Without 0, 1, i, l and o, which are easily mistaken for each other.
    static const char CHARACTERS[] = "abcdefghjkmnpqrstuvwxyz23456789";
    if (load(KEY_SETUP_PASSWORD, out, SETUP_PASSWORD_LENGTH + 1) && strlen(out) == SETUP_PASSWORD_LENGTH) return ESP_OK;
    for (int i = 0; i < SETUP_PASSWORD_LENGTH; i++) out[i] = CHARACTERS[esp_random() % (sizeof(CHARACTERS) - 1)];
    out[SETUP_PASSWORD_LENGTH] = '\0';
    return save(KEY_SETUP_PASSWORD, out);
}
