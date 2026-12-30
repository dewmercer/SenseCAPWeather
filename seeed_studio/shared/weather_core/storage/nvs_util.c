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
void nvs_util_init(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "unreadable, so erasing: %s", esp_err_to_name(err));
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

// Ends a save. handle: the open store, if opened.
// opened: whether it was opened. err: the result so far. name, key: for the log.
// Returns: ESP_OK once committed, or the first error.
static esp_err_t finish(nvs_handle_t handle, bool opened, esp_err_t err, const char *name, const char *key)
{
    if (err == ESP_OK) err = nvs_commit(handle);
    if (opened) nvs_close(handle);
    if (err != ESP_OK) ESP_LOGE(TAG, "saving %s/%s: %s", name, key, esp_err_to_name(err));
    return err;
}

// See nvs_util.h.
bool nvs_util_load_text(const char *name, const char *key, char *out, size_t size)
{
    nvs_handle_t handle;
    bool found = false;
    if (nvs_open(name, NVS_READONLY, &handle) == ESP_OK) {
        found = nvs_get_str(handle, key, out, &size) == ESP_OK;
        nvs_close(handle);
    }
    if (!found) out[0] = '\0';
    return found;
}

// See nvs_util.h.
esp_err_t nvs_util_save_text(const char *name, const char *key, const char *value)
{
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(name, NVS_READWRITE, &handle);
    const bool opened = err == ESP_OK;
    if (opened) err = value != NULL ? nvs_set_str(handle, key, value) : nvs_erase_key(handle, key);
    if (value == NULL && err == ESP_ERR_NVS_NOT_FOUND) err = ESP_OK; // there was nothing to remove
    return finish(handle, opened, err, name, key);
}

// See nvs_util.h.
int32_t nvs_util_load_i32(const char *name, const char *key, int32_t fallback)
{
    nvs_handle_t handle;
    int32_t value = fallback;
    if (nvs_open(name, NVS_READONLY, &handle) == ESP_OK) {
        nvs_get_i32(handle, key, &value); // leaves value alone on any failure
        nvs_close(handle);
    }
    return value;
}

// See nvs_util.h.
esp_err_t nvs_util_save_i32(const char *name, const char *key, int32_t value)
{
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(name, NVS_READWRITE, &handle);
    const bool opened = err == ESP_OK;
    if (opened) err = nvs_set_i32(handle, key, value);
    return finish(handle, opened, err, name, key);
}

// See nvs_util.h.
uint8_t nvs_util_load_u8(const char *name, const char *key, uint8_t fallback)
{
    nvs_handle_t handle;
    uint8_t value = fallback;
    if (nvs_open(name, NVS_READONLY, &handle) == ESP_OK) {
        nvs_get_u8(handle, key, &value); // leaves value alone on any failure
        nvs_close(handle);
    }
    return value;
}

// See nvs_util.h.
esp_err_t nvs_util_save_u8(const char *name, const char *key, uint8_t value)
{
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(name, NVS_READWRITE, &handle);
    const bool opened = err == ESP_OK;
    if (opened) err = nvs_set_u8(handle, key, value);
    return finish(handle, opened, err, name, key);
}
