// seeed_studio/reterminal/components/epaper_board/board/sht4x.c
// Purpose:
//   Implementation of board/sht4x.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "board/sht4x.h"

#include "board/board_pins.h"
#include "board/i2c_device.h"
#include "esp_log.h"
#include "model/sensor_math.h"

// Log tag.
static const char *TAG = "sht4x";
// "Measure with high precision"; takes at most 8.3 ms.
#define COMMAND_MEASURE 0xFD
// Wait for the measurement, ms.
#define MEASURE_MS 10

// See sht4x.h.
bool sht4x_read(float *celsius, float *humidity)
{
    uint8_t raw[6];
    esp_err_t err = i2c_device_query(I2C_NUM_0, PIN_SENSOR_SDA, PIN_SENSOR_SCL, SHT40_ADDRESS, COMMAND_MEASURE, MEASURE_MS,
                                     raw, sizeof(raw));
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "read failed: %s", esp_err_to_name(err));
        return false;
    }
    return sht4x_decode(raw, celsius, humidity);
}
