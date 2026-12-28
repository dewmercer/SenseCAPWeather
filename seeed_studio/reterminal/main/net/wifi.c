// seeed_studio/reterminal/main/net/wifi.c
// Purpose:
//   Implementation of net/wifi.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "net/wifi.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "esp_event.h"
#include "esp_heap_caps.h"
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
// Set in s_events once a connection has ended.
#define DISCONNECTED_BIT BIT1
// Longest wait for a connection to end, ms.
#define DISCONNECT_MS 3000
// Longest wait for the first NTP answer, ms.
#define TIME_SYNC_MS 10000
// 2025-01-01 UTC. An earlier clock has never been set.
#define EARLIEST_TIME 1735689600

// Most access points read from a scan. More than are listed, as some share a name.
#define SCAN_MAX 48

// Connection state; NULL until wifi_init().
static EventGroupHandle_t s_events;
// Whether to connect, and reconnect after a drop. False during pairing, when
// the provisioning component does the connecting.
static volatile bool s_wanted;
// The address, in network byte order; 0 when not connected.
static volatile uint32_t s_address;

// Handles Wi-Fi and address events. arg: unused. base, id: the event.
// data: the address, for IP_EVENT_STA_GOT_IP. Returns: nothing (void).
static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        s_address = ((const ip_event_got_ip_t *)data)->ip_info.ip.addr;
        xEventGroupSetBits(s_events, CONNECTED_BIT);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (s_wanted) esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        s_address = 0;
        xEventGroupClearBits(s_events, CONNECTED_BIT);
        xEventGroupSetBits(s_events, DISCONNECTED_BIT);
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
void wifi_leave(void)
{
    s_wanted = false; // no reconnecting
    xEventGroupClearBits(s_events, DISCONNECTED_BIT);
    esp_wifi_disconnect();
    xEventGroupWaitBits(s_events, DISCONNECTED_BIT, pdFALSE, pdTRUE, pdMS_TO_TICKS(DISCONNECT_MS));
}

// Leaves the current network, sets another (saving it, unless Wi-Fi settings
// are being kept in RAM) and joins it. config: the network. timeout_ms: longest
// wait to join. Returns: true once connected.
static bool join(wifi_config_t *config, uint32_t timeout_ms)
{
    wifi_leave();
    xEventGroupClearBits(s_events, CONNECTED_BIT);
    esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "set network: %s", esp_err_to_name(err));
        return false;
    }
    s_wanted = true;
    esp_wifi_connect();
    return xEventGroupWaitBits(s_events, CONNECTED_BIT, pdFALSE, pdTRUE, pdMS_TO_TICKS(timeout_ms)) & CONNECTED_BIT;
}

// See wifi.h.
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
        ESP_LOGI(TAG, "scan: %u access points, %d names", (unsigned)count, networks->count);
    } else {
        ESP_LOGW(TAG, "scan: %s", esp_err_to_name(err));
    }
    free(found);
    return err == ESP_OK;
}

// The driver's form of a network. ssid, password: as for wifi_switch(). Returns: that.
static wifi_config_t network(const char *ssid, const char *password)
{
    wifi_config_t config = {.sta = {.sae_pwe_h2e = WPA3_SAE_PWE_BOTH}};
    // Neither field needs a NUL when it's full.
    memcpy(config.sta.ssid, ssid, strnlen(ssid, sizeof(config.sta.ssid)));
    memcpy(config.sta.password, password, strnlen(password, sizeof(config.sta.password)));
    return config;
}

// See wifi.h.
bool wifi_try(const char *ssid, const char *password, uint32_t timeout_ms)
{
    wifi_config_t config = network(ssid, password);
    if (esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK) return false;
    if (join(&config, timeout_ms)) return true;
    ESP_LOGW(TAG, "can't join that network");
    wifi_leave();
    return false;
}

// See wifi.h.
bool wifi_save(const char *ssid, const char *password)
{
    wifi_config_t none = {0}, config = network(ssid, password);
    wifi_leave();
    // The driver may skip writing settings it already has in RAM, so change them first.
    esp_wifi_set_config(WIFI_IF_STA, &none);
    esp_err_t err = esp_wifi_set_storage(WIFI_STORAGE_FLASH);
    if (err == ESP_OK) err = esp_wifi_set_config(WIFI_IF_STA, &config);
    if (err != ESP_OK) ESP_LOGE(TAG, "save network: %s", esp_err_to_name(err));
    esp_wifi_set_storage(WIFI_STORAGE_RAM);
    return err == ESP_OK;
}

// See wifi.h.
bool wifi_switch(const char *ssid, const char *password, uint32_t timeout_ms)
{
    wifi_config_t before, after = network(ssid, password);
    if (esp_wifi_get_config(WIFI_IF_STA, &before) != ESP_OK) return false;
    if (join(&after, timeout_ms)) return true;
    ESP_LOGW(TAG, "can't join the new network; going back");
    join(&before, timeout_ms);
    return false;
}

// See wifi.h.
uint32_t wifi_address(void)
{
    return s_address;
}

// See wifi.h.
void wifi_address_text(uint32_t address, char out[16])
{
    const esp_ip4_addr_t ip = {.addr = address};
    if (address == 0) out[0] = '\0';
    else snprintf(out, 16, IPSTR, IP2STR(&ip));
}

// See wifi.h.
void wifi_ssid(char out[33])
{
    wifi_config_t config;
    memset(out, 0, 33);
    if (esp_wifi_get_config(WIFI_IF_STA, &config) == ESP_OK) memcpy(out, config.sta.ssid, sizeof(config.sta.ssid));
}

// See wifi.h.
void wifi_stop(void)
{
    s_wanted = false;
    s_address = 0;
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
