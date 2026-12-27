// reterminal/main/storage/settings.c
// Purpose:
//   Implementation of storage/settings.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "storage/settings.h"

#include <string.h>

#include "format/unit_preferences.h"
#include "nvs.h"
#include "storage/tile_order_store.h"
#include "storage/wind_arrow_store.h"

// NVS namespace for settings the shared stores don't cover.
#define NVS_NAMESPACE "reterminal"
// NVS key of the forecast model id, a string.
#define KEY_MODEL "model"

// Saves the forecast model. model: its id, or "". Returns: ESP_OK or the NVS error.
static esp_err_t save_model(const char *model)
{
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) return err;
    err = nvs_set_str(handle, KEY_MODEL, model);
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);
    return err;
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
    if ((err = save_model(prefs->forecast_model)) != ESP_OK && first == ESP_OK) first = err;
    return first;
}

// See settings.h.
void settings_forecast_model(char *out, size_t size)
{
    out[0] = '\0';
    nvs_handle_t handle;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle) != ESP_OK) return;
    if (nvs_get_str(handle, KEY_MODEL, out, &size) != ESP_OK) out[0] = '\0';
    nvs_close(handle);
}
