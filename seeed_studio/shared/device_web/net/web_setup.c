// seeed_studio/shared/device_web/net/web_setup.c
// Purpose:
//   Implementation of net/web_setup.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "net/web_setup.h"

#include <string.h>

#include "esp_log.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "net/setup_network.h"
#include "net/station_check.h"
#include "net/web_server.h"
#include "net/wifi.h"
#include "net/wifi_scan.h"
#include "storage/web_access.h"

// Log tag.
static const char *TAG = "web_setup";
// Longest wait to join Wi-Fi, ms.
#define WIFI_TIMEOUT_MS 20000
// Time for the browser to receive its answer before Wi-Fi changes, ms.
#define ANSWER_MS 1500

// See web_setup.h.
esp_err_t web_setup_start(const char *name, web_setup_info_t *info)
{
    static web_networks_t networks; // 1 KB is a lot for a stack
    bool own;
    memset(info, 0, sizeof(*info));
    strlcpy(info->network, name, sizeof(info->network));
    esp_err_t err = web_access_pin(info->pin, &own);
    if (err == ESP_OK && own) {
        web_access_reset_pin();
        err = web_access_pin(info->pin, &own);
    }
    if (err == ESP_OK) err = web_access_setup_password(info->password);
    if (err == ESP_OK) err = esp_wifi_start(); // for the scan; does nothing if it's already started
    wifi_scan(&networks); // before phones join, as a scan can interrupt them
    if (err == ESP_OK) err = setup_network_start(info->network, info->password);
    if (err == ESP_OK) err = web_server_start_setup(SETUP_NETWORK_ADDRESS, &networks);
    if (err != ESP_OK) ESP_LOGE(TAG, "can't start: %s", esp_err_to_name(err));
    return err;
}

// See web_setup.h.
bool web_setup_try(esp_err_t (*save)(void))
{
    static web_setup_details_t details;
    if (!web_server_take_setup(&details)) return false;
    vTaskDelay(pdMS_TO_TICKS(ANSWER_MS)); // joining may interrupt the device's own network
    web_tried_t tried = WEB_TRIED_NO_WIFI;
    if (wifi_try(details.wifi.ssid, details.wifi.password, WIFI_TIMEOUT_MS)) {
        switch (station_check_and_save(&details.station)) {
        case STATION_SAVED:
            tried = (save == NULL || save() == ESP_OK) && wifi_save(details.wifi.ssid, details.wifi.password)
                        ? WEB_TRIED_SAVED : WEB_TRIED_NOT_STORED;
            break;
        case STATION_REFUSED: tried = WEB_TRIED_REFUSED; break;
        case STATION_UNREACHABLE: tried = WEB_TRIED_UNREACHABLE; break;
        case STATION_NOT_STORED: tried = WEB_TRIED_NOT_STORED; break;
        }
        wifi_leave();
    }
    memset(&details, 0, sizeof(details));
    web_server_setup_tried(tried);
    return tried == WEB_TRIED_SAVED;
}

// See web_setup.h.
void web_setup_stop(void)
{
    web_server_stop();
    setup_network_stop();
}
