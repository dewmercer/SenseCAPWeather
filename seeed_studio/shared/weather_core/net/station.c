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

// See station.h.
esp_err_t station_fetch_readings(const sensecap_credentials_t *creds, uint32_t pause_ms, sensecap_reading_t *readings,
                                 size_t max, size_t *count)
{
    esp_err_t err = ESP_FAIL;
    for (int attempt = 1; attempt <= STATION_ATTEMPTS; attempt++) {
        if (attempt > 1) vTaskDelay(pdMS_TO_TICKS(pause_ms));
        err = sensecap_client_fetch_latest_readings(creds, readings, max, count);
        if (err == ESP_OK) break;
        ESP_LOGW(TAG, "readings, try %d of %d: %s", attempt, STATION_ATTEMPTS, esp_err_to_name(err));
    }
    return err;
}

// See station.h.
bool station_look_up_location(const sensecap_credentials_t *creds, station_location_t *location)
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
    if (!info.has_position) return true;
    err = air_quality_client_fetch_utc_offset_seconds(info.latitude, info.longitude, &location->utc_offset_s);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "UTC offset: %s", esp_err_to_name(err));
        return false;
    }
    ESP_LOGI(TAG, "local time is UTC%+ld s", location->utc_offset_s);
    return true;
}
