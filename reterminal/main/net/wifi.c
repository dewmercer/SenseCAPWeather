// reterminal/main/net/wifi.c
// Purpose:
//   Implementation of net/wifi.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "net/wifi.h"

#include <time.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

// Log tag.
static const char *TAG = "wifi";
// Set in s_events while the station has an address.
#define CONNECTED_BIT BIT0
// Longest wait for the first NTP answer, ms.
#define TIME_SYNC_MS 10000
// 2025-01-01 UTC. An earlier clock has never been set.
#define EARLIEST_TIME 1735689600

// Connection state; NULL until wifi_init().
static EventGroupHandle_t s_events;
// Whether to connect, and reconnect after a drop. False during pairing, when
// the provisioning component does the connecting.
static volatile bool s_wanted;

// Handles Wi-Fi and address events. arg: unused. base, id: the event.
// data: unused. Returns: nothing (void).
static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)data;
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        xEventGroupSetBits(s_events, CONNECTED_BIT);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (s_wanted) esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(s_events, CONNECTED_BIT);
        if (s_wanted) esp_wifi_connect();
    }
}

// See wifi.h.
void wifi_init(void)
{
    if (s_events != NULL) return;
    s_events = xEventGroupCreate();
    configASSERT(s_events != NULL);
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    const wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&config));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
}

// See wifi.h.
bool wifi_connect(uint32_t timeout_ms)
{
    wifi_init();
    s_wanted = true;
    esp_err_t err = esp_wifi_start(); // does nothing if already started
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "start: %s", esp_err_to_name(err));
        return false;
    }
    bool connected = xEventGroupWaitBits(s_events, CONNECTED_BIT, pdFALSE, pdTRUE, pdMS_TO_TICKS(timeout_ms)) & CONNECTED_BIT;
    if (!connected) ESP_LOGW(TAG, "not connected after %lu ms", (unsigned long)timeout_ms);
    return connected;
}

// See wifi.h.
void wifi_stop(void)
{
    s_wanted = false;
    if (s_events != NULL) esp_wifi_stop();
}

// See wifi.h.
bool wifi_sync_time(void)
{
    // Whether NTP is running, and whether it has answered since this wake.
    static bool started, synced;
    if (!started) {
        const esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
        started = esp_netif_sntp_init(&config) == ESP_OK;
    }
    if (started && !synced) synced = esp_netif_sntp_sync_wait(pdMS_TO_TICKS(TIME_SYNC_MS)) == ESP_OK;
    if (!synced) ESP_LOGW(TAG, "no answer from the time server");
    return time(NULL) >= EARLIEST_TIME;
}
