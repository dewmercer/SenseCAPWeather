// seeed_studio/shared/weather_core/net/wifi.c
// Purpose:
//   Implementation of net/wifi.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "net/wifi.h"

#include <stdio.h>
#include <string.h>

#include "esp_event.h"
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
// Bit of s_events: the quick attempts have all failed. Attempts continue. Only with back_off.
#define FAILING_BIT BIT1
// Bit of s_events: a connection has ended.
#define DISCONNECTED_BIT BIT2
// With back_off, the wait before trying again when the driver won't even start an attempt, ms.
#define REFUSED_DELAY_MS 5000

// How to deal with a lost network; set by wifi_set_options().
static wifi_options_t s_options = {.back_off = false, .leave_ms = 3000};
// Connection state, as the *_BIT values above. NULL until wifi_init().
static EventGroupHandle_t s_events;
// Fires the next delayed attempt. NULL until wifi_init().
static esp_timer_handle_t s_retry_timer;
// Whether this file should be on a network, and so should rejoin it. False while
// pairing drives the Wi-Fi. Set by the callers' task, read by the event and timer tasks.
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
// with back_off it schedules another. Takes no arguments. Returns: nothing (void).
static void try_now(void)
{
    const esp_err_t err = esp_wifi_connect();
    if (err == ESP_OK) return;
    ESP_LOGW(TAG, "connect: %s", esp_err_to_name(err));
    if (s_options.back_off) try_later(REFUSED_DELAY_MS);
}

// Timer callback for a delayed attempt. arg: unused. Returns: nothing (void).
static void on_retry_timer(void *arg)
{
    (void)arg;
    if (s_wanted && !(xEventGroupGetBits(s_events) & CONNECTED_BIT)) try_now();
}

// Notes that a connection ended or an attempt failed, and starts the next if the
// network is wanted. reason: the driver's, a wifi_err_reason_t. Returns: nothing (void).
static void on_disconnected(int reason)
{
    s_address = 0;
    xEventGroupClearBits(s_events, CONNECTED_BIT);
    xEventGroupSetBits(s_events, DISCONNECTED_BIT);
    if (!s_wanted) return;
    s_failures++;
    const uint32_t delay_ms = s_options.back_off ? retry_wifi_delay_ms(s_failures) : 0;
    ESP_LOGW(TAG, "disconnected (reason %d), attempt %u in %u ms", reason, s_failures, (unsigned)delay_ms);
    if (delay_ms == 0) {
        try_now();
    } else {
        xEventGroupSetBits(s_events, FAILING_BIT);
        try_later(delay_ms);
    }
}

// Handles Wi-Fi and address events. arg: unused. base, id: the event. data: its
// details; for a disconnection a wifi_event_sta_disconnected_t, for an address
// an ip_event_got_ip_t. Returns: nothing (void).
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
        on_disconnected(((const wifi_event_sta_disconnected_t *)data)->reason);
    }
}

// See wifi.h.
void wifi_set_options(const wifi_options_t *options)
{
    s_options = *options;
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

// See wifi.h.
esp_err_t wifi_start(void)
{
    wifi_init();
    s_wanted = true;
    const esp_err_t err = esp_wifi_start(); // its event starts the first attempt; does nothing if already started
    if (err != ESP_OK) ESP_LOGE(TAG, "start: %s", esp_err_to_name(err));
    return err;
}

// See wifi.h.
bool wifi_wait(uint32_t timeout_ms)
{
    const EventBits_t bits =
        xEventGroupWaitBits(s_events, CONNECTED_BIT | FAILING_BIT, pdFALSE, pdFALSE, pdMS_TO_TICKS(timeout_ms));
    if (!(bits & CONNECTED_BIT)) ESP_LOGW(TAG, "not connected yet");
    return bits & CONNECTED_BIT;
}

// See wifi.h.
bool wifi_connect(uint32_t timeout_ms)
{
    return wifi_start() == ESP_OK && wifi_wait(timeout_ms);
}

// See wifi.h.
void wifi_leave(void)
{
    s_wanted = false; // no rejoining
    esp_timer_stop(s_retry_timer);
    xEventGroupClearBits(s_events, DISCONNECTED_BIT);
    if (esp_wifi_disconnect() == ESP_OK) { // fails if the driver isn't started, and then no event follows
        xEventGroupWaitBits(s_events, DISCONNECTED_BIT, pdFALSE, pdTRUE, pdMS_TO_TICKS(s_options.leave_ms));
    }
}

// See wifi.h.
void wifi_keep(void)
{
    s_failures = 0;
    s_wanted = true;
    if (!(xEventGroupGetBits(s_events) & CONNECTED_BIT)) try_now();
}

// The driver's form of a network. ssid, password: as in wifi.h. Returns: that.
static wifi_config_t network(const char *ssid, const char *password)
{
    wifi_config_t config = {.sta = {.sae_pwe_h2e = WPA3_SAE_PWE_BOTH}};
    // Neither field needs a NUL when it's full.
    memcpy(config.sta.ssid, ssid, strnlen(ssid, sizeof(config.sta.ssid)));
    memcpy(config.sta.password, password, strnlen(password, sizeof(config.sta.password)));
    config.sta.threshold.authmode = password[0] == '\0' ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;
    return config;
}

// Sets a network (saving it, unless Wi-Fi settings are being kept in RAM) and
// joins it. Call wifi_leave() first. config: the network. timeout_ms: longest
// wait. Returns: true once connected.
static bool join(wifi_config_t *config, uint32_t timeout_ms)
{
    xEventGroupClearBits(s_events, CONNECTED_BIT | FAILING_BIT);
    const esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "set network: %s", esp_err_to_name(err));
        return false;
    }
    wifi_keep();
    return wifi_wait(timeout_ms);
}

// See wifi.h.
bool wifi_try(const char *ssid, const char *password, uint32_t timeout_ms)
{
    wifi_config_t config = network(ssid, password);
    wifi_leave();
    esp_err_t err = esp_wifi_start(); // does nothing if it's already started
    if (err == ESP_OK) err = esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "try network: %s", esp_err_to_name(err));
        return false;
    }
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
    wifi_config_t none = {0}, config = network(ssid, password);
    const bool joined = wifi_try(ssid, password, timeout_ms);
    if (joined) wifi_leave();
    // Erases the saved network either way. That also changes the settings in
    // RAM: the driver may skip saving any that it already has there.
    esp_wifi_set_storage(WIFI_STORAGE_FLASH);
    esp_wifi_set_config(WIFI_IF_STA, &none);
    if (!joined) return false;
    const esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &config);
    if (err != ESP_OK) ESP_LOGE(TAG, "save network: %s", esp_err_to_name(err));
    return err == ESP_OK;
}

// See wifi.h.
bool wifi_switch(const char *ssid, const char *password, uint32_t timeout_ms)
{
    wifi_config_t before, after = network(ssid, password);
    if (esp_wifi_get_config(WIFI_IF_STA, &before) != ESP_OK) return false;
    wifi_leave();
    if (join(&after, timeout_ms)) return true;
    ESP_LOGW(TAG, "can't join the new network; going back");
    wifi_leave();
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
void wifi_stop(void)
{
    s_wanted = false;
    s_address = 0;
    if (s_events == NULL) return;
    esp_timer_stop(s_retry_timer);
    esp_wifi_stop();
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
