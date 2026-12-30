// seeed_studio/shared/weather_core/net/time_sync.c
// Purpose:
//   Implementation of net/time_sync.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "net/time_sync.h"

#include "esp_log.h"
#include "esp_netif_sntp.h"
#include "esp_sntp.h" // esp_sntp_set_sync_interval()
#include "freertos/FreeRTOS.h"

// Log tag.
static const char *TAG = "time_sync";
// Longest wait for the first answer, ms.
#define FIRST_WAIT_MS 10000
// How often the clock is set again, ms.
#define INTERVAL_MS (60UL * 60UL * 1000UL)

// Logs each answer. now: the new time; never NULL. Returns: nothing (void).
static void on_sync(struct timeval *now)
{
    struct tm utc;
    char text[24];
    gmtime_r(&now->tv_sec, &utc);
    strftime(text, sizeof(text), "%Y-%m-%d %H:%M:%S", &utc);
    ESP_LOGI(TAG, "clock set: %s UTC", text);
}

// See time_sync.h.
bool time_sync(void)
{
    // Whether NTP is running, and whether it has answered.
    static bool started, synced;
    if (!started) {
        esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
        config.sync_cb = on_sync;
        started = esp_netif_sntp_init(&config) == ESP_OK;
        if (started) esp_sntp_set_sync_interval(INTERVAL_MS);
    }
    if (started && !synced) synced = esp_netif_sntp_sync_wait(pdMS_TO_TICKS(FIRST_WAIT_MS)) == ESP_OK;
    if (!synced) ESP_LOGW(TAG, "no answer from the time server yet");
    return time(NULL) >= TIME_SYNC_EARLIEST;
}
