// seeed_studio/shared/weather_core/storage/credentials_store.c
// Purpose:
//   NVS persistence of the SenseCAP credentials; see storage/credentials_store.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "storage/credentials_store.h"

#include <string.h>

#include "esp_log.h"
#include "nvs.h"
#include "storage/nvs_util.h"

// ESP_LOG tag for every log line this file emits. Fixed string.
static const char *TAG = "credentials_store";

// Own NVS namespace, separate from the Wi-Fi provisioning manager's own
// state in the same physical "nvs" partition.
// Fixed string, never changes at runtime.
static const char *NVS_NAMESPACE = "sensecap_creds";

// NVS key under NVS_NAMESPACE that stores the device_eui string. Fixed,
// never changes at runtime.
static const char *KEY_DEVICE_EUI = "device_eui";
// NVS key under NVS_NAMESPACE that stores the api_id string. Fixed, never
// changes at runtime.
static const char *KEY_API_ID = "api_id";
// NVS key under NVS_NAMESPACE that stores the api_key string. Fixed,
// never changes at runtime.
static const char *KEY_API_KEY = "api_key";

// See credentials_store.h for this function's full argument/return-value
// contract.
esp_err_t credentials_store_load(sensecap_credentials_t *out)
{
    esp_err_t err = nvs_util_get_str(NVS_NAMESPACE, KEY_DEVICE_EUI, out->device_eui, sizeof(out->device_eui));
    const esp_err_t id_err = nvs_util_get_str(NVS_NAMESPACE, KEY_API_ID, out->api_id, sizeof(out->api_id));
    const esp_err_t key_err = nvs_util_get_str(NVS_NAMESPACE, KEY_API_KEY, out->api_key, sizeof(out->api_key));
    if (err == ESP_OK) err = id_err;
    if (err == ESP_OK) err = key_err;
    if (err != ESP_OK) ESP_LOGW(TAG, "incomplete or missing record (%s)", esp_err_to_name(err));
    return err;
}

// See credentials_store.h for this function's full argument/return-value
// contract.
esp_err_t credentials_store_save(const sensecap_credentials_t *creds)
{
    esp_err_t err = nvs_util_set_str(NVS_NAMESPACE, KEY_DEVICE_EUI, creds->device_eui);
    if (err == ESP_OK) err = nvs_util_set_str(NVS_NAMESPACE, KEY_API_ID, creds->api_id);
    if (err == ESP_OK) err = nvs_util_set_str(NVS_NAMESPACE, KEY_API_KEY, creds->api_key);
    if (err == ESP_OK) ESP_LOGI(TAG, "credentials saved for device_eui=%s", creds->device_eui);
    return err;
}

// See credentials_store.h for this function's full argument/return-value
// contract.
esp_err_t credentials_store_clear(void)
{
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_erase_all(handle);
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);
    return err;
}

// See credentials_store.h for this function's full argument/return-value
// contract.
bool credentials_store_has_credentials(void)
{
    sensecap_credentials_t creds;
    return credentials_store_load(&creds) == ESP_OK;
}
