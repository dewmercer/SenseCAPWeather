// seeed_studio/shared/weather_core/net/time_sync.c
// Purpose:
//   Implementation of net/time_sync.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "net/time_sync.h"

#include <stdint.h>
#include <sys/time.h>
#include <time.h>

#include "esp_err.h"
#include "esp_log.h"
#include "esp_netif_sntp.h"
#include "esp_sntp.h" // esp_sntp_set_sync_interval(), which esp_netif_sntp.h doesn't have
#include "freertos/FreeRTOS.h"

// Log tag.
static const char *TAG = "time_sync";
// Longest wait for the first answer, ms.
#define FIRST_ANSWER_MS 10000
// Time between later corrections, ms: one hour.
#define INTERVAL_MS (60UL * 60UL * 1000UL)
// 2025-01-01 UTC. An earlier clock has never been set.
#define EARLIEST_TIME 1735689600

// Logs each correction. now: the new time. Returns: nothing (void).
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
    // Whether NTP is running, and whether it has answered since this start.
    static bool started, synced;
    if (!started) {
        esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
        config.sync_cb = on_sync;
        const esp_err_t err = esp_netif_sntp_init(&config);
        started = err == ESP_OK;
        if (started) esp_sntp_set_sync_interval(INTERVAL_MS);
        else ESP_LOGE(TAG, "can't start: %s", esp_err_to_name(err));
    }
    if (started && !synced) synced = esp_netif_sntp_sync_wait(pdMS_TO_TICKS(FIRST_ANSWER_MS)) == ESP_OK;
    if (!synced) ESP_LOGW(TAG, "no answer from the time server yet");
    return time(NULL) >= EARLIEST_TIME;
}
