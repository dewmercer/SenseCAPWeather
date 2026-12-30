// seeed_studio/shared/weather_core/storage/nvs_util.c
// Purpose:
//   Implementation of storage/nvs_util.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "storage/nvs_util.h"

#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

// Log tag.
static const char *TAG = "nvs_util";

// See nvs_util.h.
esp_err_t nvs_util_init(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGE(TAG, "storage can't be read (%s); erasing it", esp_err_to_name(err));
        err = nvs_flash_erase();
        if (err == ESP_OK) err = nvs_flash_init();
    }
    return err;
}

// Ends a save: commits it if it worked, closes the handle and logs a failure.
// handle: open for writing. key: what was saved. err: how it went.
// Returns: err, or the commit's error.
static esp_err_t finish(nvs_handle_t handle, const char *key, esp_err_t err)
{
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);
    if (err != ESP_OK) ESP_LOGE(TAG, "can't save %s: %s", key, esp_err_to_name(err));
    return err;
}

// Opens a namespace for writing. space: which. key: what's to be saved, for the
// log. handle: receives it. Returns: ESP_OK or the NVS error, which is logged.
static esp_err_t open_to_save(const char *space, const char *key, nvs_handle_t *handle)
{
    const esp_err_t err = nvs_open(space, NVS_READWRITE, handle);
    if (err != ESP_OK) ESP_LOGE(TAG, "can't open %s to save %s: %s", space, key, esp_err_to_name(err));
    return err;
}

// See nvs_util.h.
esp_err_t nvs_util_get_str(const char *space, const char *key, char *out, size_t size)
{
    nvs_handle_t handle;
    esp_err_t err = nvs_open(space, NVS_READONLY, &handle);
    if (err == ESP_OK) {
        err = nvs_get_str(handle, key, out, &size);
        nvs_close(handle);
    }
    if (err != ESP_OK) out[0] = '\0';
    return err;
}

// See nvs_util.h.
esp_err_t nvs_util_set_str(const char *space, const char *key, const char *value)
{
    nvs_handle_t handle;
    esp_err_t err = open_to_save(space, key, &handle);
    if (err != ESP_OK) return err;
    err = value != NULL ? nvs_set_str(handle, key, value) : nvs_erase_key(handle, key);
    if (value == NULL && err == ESP_ERR_NVS_NOT_FOUND) err = ESP_OK; // nothing to remove
    return finish(handle, key, err);
}

// See nvs_util.h.
int32_t nvs_util_get_i32(const char *space, const char *key, int32_t fallback)
{
    nvs_handle_t handle;
    int32_t value;
    if (nvs_open(space, NVS_READONLY, &handle) != ESP_OK) return fallback;
    if (nvs_get_i32(handle, key, &value) != ESP_OK) value = fallback;
    nvs_close(handle);
    return value;
}

// See nvs_util.h.
esp_err_t nvs_util_set_i32(const char *space, const char *key, int32_t value)
{
    nvs_handle_t handle;
    const esp_err_t err = open_to_save(space, key, &handle);
    return err != ESP_OK ? err : finish(handle, key, nvs_set_i32(handle, key, value));
}

// See nvs_util.h.
uint8_t nvs_util_get_u8(const char *space, const char *key, uint8_t fallback)
{
    nvs_handle_t handle;
    uint8_t value;
    if (nvs_open(space, NVS_READONLY, &handle) != ESP_OK) return fallback;
    if (nvs_get_u8(handle, key, &value) != ESP_OK) value = fallback;
    nvs_close(handle);
    return value;
}

// See nvs_util.h.
esp_err_t nvs_util_set_u8(const char *space, const char *key, uint8_t value)
{
    nvs_handle_t handle;
    const esp_err_t err = open_to_save(space, key, &handle);
    return err != ESP_OK ? err : finish(handle, key, nvs_set_u8(handle, key, value));
}
