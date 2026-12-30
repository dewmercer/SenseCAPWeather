// seeed_studio/shared/device_web/net/wifi_scan.c
// Purpose:
//   Implementation of net/wifi_scan.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "net/wifi_scan.h"

#include <stdlib.h>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_wifi.h"

// Log tag.
static const char *TAG = "wifi_scan";
// Most access points read from a scan. More than are listed, as some share a name.
#define SCAN_MAX 48

// See wifi_scan.h.
bool wifi_scan(web_networks_t *networks)
{
    uint16_t count = SCAN_MAX;
    wifi_ap_record_t *found = heap_caps_calloc(SCAN_MAX, sizeof(*found), MALLOC_CAP_SPIRAM);
    if (found == NULL) return false;
    esp_err_t err = esp_wifi_scan_start(NULL, true);
    if (err == ESP_OK) err = esp_wifi_scan_get_ap_records(&count, found); // strongest first; frees the driver's list
    if (err == ESP_OK) {
        networks->count = 0;
        for (int i = 0; i < count; i++) web_networks_add(networks, (const char *)found[i].ssid);
        ESP_LOGI(TAG, "%u access points, %d names", (unsigned)count, networks->count);
    } else {
        ESP_LOGW(TAG, "%s", esp_err_to_name(err));
    }
    free(found);
    return err == ESP_OK;
}
