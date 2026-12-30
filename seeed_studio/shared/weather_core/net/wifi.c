// seeed_studio/shared/weather_core/net/wifi.c
// Purpose:
//   Implementation of net/wifi.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "net/wifi.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "net/retry.h"

// Log tag.
static const char *TAG = "wifi";
// Bit of s_events: connected, with an IP address.
#define CONNECTED_BIT BIT0
// Bit of s_events: the quick attempts have all failed. Attempts continue.
#define FAILING_BIT BIT1
// Bit of s_events: a connection, or an attempt at one, has ended.
#define DISCONNECTED_BIT BIT2
// Longest wait for a connection to end, ms.
#define DISCONNECT_MS 3000
// Wait before trying again when the driver won't even start an attempt, ms.
#define REFUSED_DELAY_MS 5000
// Most access points read from a scan.
#define SCAN_MAX 48

// Connection state, as the *_BIT values above. NULL until wifi_init().
static EventGroupHandle_t s_events;
// Fires the next delayed attempt. NULL until wifi_init().
static esp_timer_handle_t s_retry_timer;
// Whether this file should be joined to a network, and so should rejoin it.
// False while pairing drives the Wi-Fi. Set by the callers' task, read by the
// event and timer tasks.
static volatile bool s_wanted;
// Disconnections since the last connection. Any value; 0 once connected.
static volatile unsigned s_failures;
// The address, in network byte order; 0 when not connected.
static volatile uint32_t s_address;

// Schedules the next attempt. delay_ms: how long from now, at least 1.
// Returns: nothing (void).
static void try_later(uint32_t delay_ms)
{
    esp_timer_stop(s_retry_timer); // an error only means that it wasn't running
    esp_timer_start_once(s_retry_timer, (uint64_t)delay_ms * 1000);
}

// Starts an attempt to join. If the driver refuses, no event will follow, so
// it schedules another. Takes no arguments. Returns: nothing (void).
static void try_now(void)
{
    esp_err_t err = esp_wifi_connect();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "connect: %s", esp_err_to_name(err));
        try_later(REFUSED_DELAY_MS);
    }
}

// Whether there's a connection now. Takes no arguments. Returns: true if so.
static bool connected(void)
{
    return xEventGroupGetBits(s_events) & CONNECTED_BIT;
}

// Timer callback for a delayed attempt. arg: unused. Returns: nothing (void).
static void on_retry_timer(void *arg)
{
    (void)arg;
    if (s_wanted && !connected()) try_now();
}

// Handles the Wi-Fi driver's events: starts the first attempt, and another
// each time one fails or the network is lost.
// arg: unused. base, id: the event. data: its details; for a disconnection a
// wifi_event_sta_disconnected_t, for an address an ip_event_got_ip_t.
// Returns: nothing (void).
static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const esp_netif_ip_info_t *info = &((const ip_event_got_ip_t *)data)->ip_info;
        ESP_LOGI(TAG, "connected, address " IPSTR, IP2STR(&info->ip));
        s_address = info->ip.addr;
        s_failures = 0;
        xEventGroupClearBits(s_events, FAILING_BIT);
        xEventGroupSetBits(s_events, CONNECTED_BIT);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (s_wanted) try_now();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_CONNECTED) {
        esp_timer_stop(s_retry_timer);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        s_address = 0;
        xEventGroupClearBits(s_events, CONNECTED_BIT);
        xEventGroupSetBits(s_events, DISCONNECTED_BIT);
        if (!s_wanted) return;
        s_failures++;
        const uint32_t delay_ms = retry_wifi_delay_ms(s_failures);
        ESP_LOGW(TAG, "disconnected (reason %d), attempt %u in %u ms",
                 ((const wifi_event_sta_disconnected_t *)data)->reason, s_failures, (unsigned)delay_ms);
        if (delay_ms == 0) {
            try_now();
        } else {
            xEventGroupSetBits(s_events, FAILING_BIT);
            try_later(delay_ms);
        }
    }
}

// See wifi.h.
void wifi_init(void)
{
    if (s_events != NULL) return;
    s_events = xEventGroupCreate();
    configASSERT(s_events != NULL);
    const esp_timer_create_args_t timer = {.callback = on_retry_timer, .name = "wifi_retry"};
    ESP_ERROR_CHECK(esp_timer_create(&timer, &s_retry_timer));
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    const wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&config));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
}

// Waits for the connection. timeout_ms: longest wait. Returns: as wifi_connect().
static bool wait(uint32_t timeout_ms)
{
    return xEventGroupWaitBits(s_events, CONNECTED_BIT | FAILING_BIT, pdFALSE, pdFALSE, pdMS_TO_TICKS(timeout_ms)) &
           CONNECTED_BIT;
}

// See wifi.h.
bool wifi_connect(uint32_t timeout_ms)
{
    wifi_init();
    if (s_wanted) {
        // Attempts are being made. If they're down to one now and then, start afresh.
        if (!connected() && (xEventGroupGetBits(s_events) & FAILING_BIT)) wifi_keep();
    } else {
        s_failures = 0;
        xEventGroupClearBits(s_events, FAILING_BIT);
        s_wanted = true;
        const esp_err_t err = esp_wifi_start(); // its event starts the first attempt
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "start: %s", esp_err_to_name(err));
            s_wanted = false; // so that the next call starts it again
            return false;
        }
    }
    const bool joined = wait(timeout_ms);
    if (!joined) ESP_LOGW(TAG, "not connected yet");
    return joined;
}

// See wifi.h.
void wifi_leave(void)
{
    s_wanted = false;
    esp_timer_stop(s_retry_timer);
    xEventGroupClearBits(s_events, DISCONNECTED_BIT);
    if (esp_wifi_disconnect() == ESP_OK) { // fails if the driver isn't started
        xEventGroupWaitBits(s_events, DISCONNECTED_BIT, pdFALSE, pdTRUE, pdMS_TO_TICKS(DISCONNECT_MS));
    }
}

// See wifi.h.
void wifi_keep(void)
{
    esp_timer_stop(s_retry_timer);
    s_failures = 0;
    xEventGroupClearBits(s_events, FAILING_BIT);
    s_wanted = true;
    if (!connected()) try_now();
}

// See wifi.h.
void wifi_stop(void)
{
    s_wanted = false;
    s_address = 0;
    if (s_events == NULL) return;
    esp_timer_stop(s_retry_timer);
    esp_wifi_stop();
}

// Leaves the current network, sets another (saving it, unless Wi-Fi settings
// are being kept in RAM) and joins it. config: the network. timeout_ms: longest
// wait to join. Returns: true once connected.
static bool join(wifi_config_t *config, uint32_t timeout_ms)
{
    wifi_leave();
    esp_err_t err = esp_wifi_start(); // does nothing if it's already started
    if (err == ESP_OK) err = esp_wifi_set_config(WIFI_IF_STA, config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "set network: %s", esp_err_to_name(err));
        return false;
    }
    xEventGroupClearBits(s_events, CONNECTED_BIT);
    wifi_keep();
    return wait(timeout_ms);
}

// The driver's form of a network. ssid, password: see wifi.h. Returns: that.
static wifi_config_t network(const char *ssid, const char *password)
{
    wifi_config_t config = {.sta = {.sae_pwe_h2e = WPA3_SAE_PWE_BOTH}};
    // Neither field needs a NUL when it's full.
    memcpy(config.sta.ssid, ssid, strnlen(ssid, sizeof(config.sta.ssid)));
    memcpy(config.sta.password, password, strnlen(password, sizeof(config.sta.password)));
    config.sta.threshold.authmode = password[0] == '\0' ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;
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
bool wifi_try_and_save(const char *ssid, const char *password, uint32_t timeout_ms)
{
    if (wifi_try(ssid, password, timeout_ms) && wifi_save(ssid, password)) return true;
    // Pairing that wasn't finished may have saved a network it never joined.
    wifi_config_t none = {0};
    esp_wifi_set_storage(WIFI_STORAGE_FLASH);
    esp_wifi_set_config(WIFI_IF_STA, &none);
    return false;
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
esp_err_t wifi_forget(void)
{
    s_wanted = false;
    return esp_wifi_restore();
}

// See wifi.h.
bool wifi_scan(wifi_found_cb_t found, void *context)
{
    uint16_t count = SCAN_MAX;
    wifi_ap_record_t *records = heap_caps_calloc(SCAN_MAX, sizeof(*records), MALLOC_CAP_SPIRAM);
    if (records == NULL) return false;
    esp_err_t err = esp_wifi_scan_start(NULL, true);
    if (err == ESP_OK) err = esp_wifi_scan_get_ap_records(&count, records); // strongest first; frees the driver's list
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "scan: %u access points", (unsigned)count);
        for (int i = 0; i < count; i++) found(context, (const char *)records[i].ssid);
    } else {
        ESP_LOGW(TAG, "scan: %s", esp_err_to_name(err));
    }
    free(records);
    return err == ESP_OK;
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
