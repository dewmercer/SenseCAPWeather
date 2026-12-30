// seeed_studio/shared/weather_core/net/station.c
// Purpose:
//   Implementation of net/station.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "net/station.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "net/air_quality_client.h"

// Log tag.
static const char *TAG = "station";
// Tries at getting the readings.
#define ATTEMPTS 3

// See station.h.
esp_err_t station_fetch_readings(const sensecap_credentials_t *creds, sensecap_reading_t *readings,
                                 size_t max_readings, size_t *count, uint32_t retry_ms)
{
    esp_err_t err = ESP_FAIL;
    for (int attempt = 1; attempt <= ATTEMPTS; attempt++) {
        if (attempt > 1) vTaskDelay(pdMS_TO_TICKS(retry_ms));
        err = sensecap_client_fetch_latest_readings(creds, readings, max_readings, count);
        if (err == ESP_OK) break;
        ESP_LOGW(TAG, "readings: %s (attempt %d of %d)", esp_err_to_name(err), attempt, ATTEMPTS);
    }
    return err;
}

// See station.h.
bool station_update_location(const sensecap_credentials_t *creds, station_location_t *location)
{
    sensecap_device_info_t info;
    esp_err_t err = sensecap_client_fetch_device_info(creds, &info);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "position: %s", esp_err_to_name(err));
        return false;
    }
    location->has_position = info.has_position;
    location->latitude = info.latitude;
    location->longitude = info.longitude;
    if (!info.has_position) return true; // sensecap_client.c has logged it
    long offset = 0;
    err = air_quality_client_fetch_utc_offset_seconds(info.latitude, info.longitude, &offset);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "time zone: %s", esp_err_to_name(err));
        return false;
    }
    location->utc_offset_s = offset;
    ESP_LOGI(TAG, "local time is UTC%+ld s", offset);
    return true;
}
