// seeed_studio/indicator/main/net/wifi_link.c
// Purpose:
//   Implementation of net/wifi_link.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "net/wifi_link.h"

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "net/retry.h"

// ESP_LOG tag for this file.
static const char *TAG = "wifi_link";

// Bit of s_events: connected, with an IP address.
#define CONNECTED_BIT BIT0
// Bit of s_events: the quick attempts have all failed. Attempts continue.
#define FAILING_BIT BIT1
// Bit of s_events: a disconnection has been reported.
#define DISCONNECTED_BIT BIT2

// Longest wait for the driver to report that it has disconnected, ms.
#define DISCONNECT_MS 1000
// Wait before trying again when the driver won't even start an attempt, ms.
#define REFUSED_DELAY_MS 5000

// Connection state, as the *_BIT values above. NULL until wifi_link_init().
static EventGroupHandle_t s_events = NULL;
// Fires the next delayed attempt. NULL until wifi_link_init().
static esp_timer_handle_t s_retry_timer = NULL;
// Whether this file should be joined to a network, and so should rejoin it.
// False while pairing drives the Wi-Fi. Set by the callers' task, read by the
// event and timer tasks.
static volatile bool s_wanted = false;
// Disconnections since the last connection. Any value; 0 once connected.
static volatile unsigned s_failures = 0;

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

// Timer callback for a delayed attempt. arg: unused. Returns: nothing (void).
static void on_retry_timer(void *arg)
{
    (void)arg;
    if (s_wanted && !(xEventGroupGetBits(s_events) & CONNECTED_BIT)) try_now();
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
        ESP_LOGI(TAG, "connected, address " IPSTR, IP2STR(&((ip_event_got_ip_t *)data)->ip_info.ip));
        s_failures = 0;
        xEventGroupClearBits(s_events, FAILING_BIT);
        xEventGroupSetBits(s_events, CONNECTED_BIT);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (s_wanted) try_now();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_CONNECTED) {
        esp_timer_stop(s_retry_timer);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(s_events, CONNECTED_BIT);
        xEventGroupSetBits(s_events, DISCONNECTED_BIT);
        if (!s_wanted) return;
        s_failures++;
        const uint32_t delay_ms = retry_wifi_delay_ms(s_failures);
        ESP_LOGW(TAG, "disconnected (reason %d), attempt %u in %u ms",
                 ((wifi_event_sta_disconnected_t *)data)->reason, s_failures, (unsigned)delay_ms);
        if (delay_ms == 0) {
            try_now();
        } else {
            xEventGroupSetBits(s_events, FAILING_BIT);
            try_later(delay_ms);
        }
    }
}

// See wifi_link.h.
void wifi_link_init(void)
{
    s_events = xEventGroupCreate();
    configASSERT(s_events != NULL);
    const esp_timer_create_args_t timer = {.callback = on_retry_timer, .name = "wifi_retry"};
    ESP_ERROR_CHECK(esp_timer_create(&timer, &s_retry_timer));

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&config));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
}

// See wifi_link.h.
void wifi_link_start(void)
{
    s_wanted = true;
    ESP_ERROR_CHECK(esp_wifi_start()); // its event starts the first attempt
}

// See wifi_link.h.
bool wifi_link_wait(uint32_t timeout_ms)
{
    return xEventGroupWaitBits(s_events, CONNECTED_BIT | FAILING_BIT, pdFALSE, pdFALSE, pdMS_TO_TICKS(timeout_ms)) &
           CONNECTED_BIT;
}

// See wifi_link.h.
void wifi_link_release(void)
{
    s_wanted = false;
    esp_timer_stop(s_retry_timer);
    xEventGroupClearBits(s_events, DISCONNECTED_BIT);
    if (esp_wifi_disconnect() == ESP_OK) { // fails if the driver isn't started
        xEventGroupWaitBits(s_events, DISCONNECTED_BIT, pdFALSE, pdTRUE, pdMS_TO_TICKS(DISCONNECT_MS));
    }
}

// See wifi_link.h.
void wifi_link_keep(void)
{
    s_failures = 0;
    s_wanted = true;
    if (!(xEventGroupGetBits(s_events) & CONNECTED_BIT)) try_now();
}

// See wifi_link.h.
bool wifi_link_try_and_save(const char *ssid, const char *password, uint32_t timeout_ms)
{
    wifi_config_t none = {0}, config = {.sta = {.sae_pwe_h2e = WPA3_SAE_PWE_BOTH}};
    // Neither field needs a NUL when it's full.
    memcpy(config.sta.ssid, ssid, strnlen(ssid, sizeof(config.sta.ssid)));
    memcpy(config.sta.password, password, strnlen(password, sizeof(config.sta.password)));
    config.sta.threshold.authmode = password[0] == '\0' ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;

    wifi_link_release();
    esp_err_t err = esp_wifi_start(); // does nothing if it's already started
    if (err == ESP_OK) err = esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if (err == ESP_OK) err = esp_wifi_set_config(WIFI_IF_STA, &config);
    bool joined = false;
    if (err == ESP_OK) {
        xEventGroupClearBits(s_events, CONNECTED_BIT | FAILING_BIT);
        wifi_link_keep();
        joined = wifi_link_wait(timeout_ms);
        wifi_link_release();
    }
    // Erases the saved network either way. That also changes the settings in
    // RAM: the driver may skip saving any that it already has there.
    esp_wifi_set_storage(WIFI_STORAGE_FLASH);
    esp_wifi_set_config(WIFI_IF_STA, &none);
    if (joined) err = esp_wifi_set_config(WIFI_IF_STA, &config);
    if (err != ESP_OK) ESP_LOGE(TAG, "try and save: %s", esp_err_to_name(err));
    return joined && err == ESP_OK;
}

// See wifi_link.h.
esp_err_t wifi_link_forget(void)
{
    s_wanted = false;
    return esp_wifi_restore();
}
