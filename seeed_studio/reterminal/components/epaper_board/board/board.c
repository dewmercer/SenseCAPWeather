// seeed_studio/reterminal/components/epaper_board/board/board.c
// Purpose:
//   Implementation of board/board.h for the reTerminal E1002.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "board/board.h"

#include "board/board_pins.h"
#include "board/i2c_device.h"
#include "board/sht4x.h"
#include "esp_log.h"

// Log tag.
static const char *TAG = "board";
// Charger register whose top bit (BUS_GD) says a good input supply is
// attached. Zephyr's driver uses it the same way. Only read: the charge
// settings are left as the hardware sets them.
#define CHARGER_REG_INPUT 0x0A
#define CHARGER_BUS_GOOD 0x80

// See board.h.
void board_init(void)
{
    const gpio_config_t outputs = {
        .pin_bit_mask = 1ULL << PIN_SD_POWER | 1ULL << PIN_MIC_POWER,
        .mode = GPIO_MODE_OUTPUT,
    };
    gpio_set_level(PIN_SD_POWER, 0);
    gpio_set_level(PIN_MIC_POWER, 0);
    ESP_ERROR_CHECK(gpio_config(&outputs));
}

// See board.h. Asks the charger chip.
bool board_supplied(void)
{
    uint8_t value;
    esp_err_t err = i2c_device_query(I2C_NUM_1, PIN_CHARGER_SDA, PIN_CHARGER_SCL, SY6974B_ADDRESS, CHARGER_REG_INPUT, 0,
                                     &value, 1);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "charger: %s; assuming battery", esp_err_to_name(err));
        return false;
    }
    return value & CHARGER_BUS_GOOD;
}

// See board.h.
bool board_read_indoor(float *celsius, float *humidity)
{
    return sht4x_read(celsius, humidity);
}
