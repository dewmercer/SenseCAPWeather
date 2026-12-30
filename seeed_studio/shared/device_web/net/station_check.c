// seeed_studio/shared/device_web/net/station_check.c
// Purpose:
//   Implementation of net/station_check.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "net/station_check.h"

#include <string.h>

#include "net/sensecap_client.h"

// See station_check.h.
station_check_t station_check_and_save(const sensecap_credentials_t *station)
{
    sensecap_reading_t reading; // one is enough to know
    size_t count;
    const esp_err_t err = sensecap_client_fetch_latest_readings(station, &reading, 1, &count);
    if (err == ESP_ERR_INVALID_RESPONSE) return STATION_REFUSED;
    if (err != ESP_OK) return STATION_UNREACHABLE;
    sensecap_credentials_t before = {0};
    const bool had = credentials_store_load(&before) == ESP_OK;
    station_check_t result = STATION_SAVED;
    if (credentials_store_save(station) != ESP_OK) {
        result = STATION_NOT_STORED;
        if (had) credentials_store_save(&before); // it may have saved some of them
        else credentials_store_clear();
    }
    memset(&before, 0, sizeof(before));
    return result;
}
