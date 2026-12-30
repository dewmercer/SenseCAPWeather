// seeed_studio/reterminal/main/main.c
// Purpose:
//   Firmware entry point for the reTerminal E1002: describes the device to the
//   shared app (seeed_studio/shared/epaper_app/) and starts it.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "board/board_pins.h"
#include "board/epd_ed2208.h"
#include "board/i2c_device.h"
#include "board/sht4x.h"
#include "epaper_app.h"
#include "esp_log.h"
#include "profile.h"

// Log tag.
static const char *TAG = "main";
// Charger register whose top bit (BUS_GD) says a good input supply is
// attached. Zephyr's driver uses it the same way. Only read: the charge
// settings are left as the hardware sets them.
#define CHARGER_REG_INPUT 0x0A
#define CHARGER_BUS_GOOD 0x80

// ../THIRD_PARTY_LICENSES.txt, embedded with a NUL at the end.
extern const char s_licenses[] asm("_binary_THIRD_PARTY_LICENSES_txt_start");

// board_t's init(): switches off the parts this firmware doesn't use. Takes no
// arguments. Returns: nothing (void).
static void init(void)
{
    const gpio_config_t outputs = {
        .pin_bit_mask = 1ULL << PIN_SD_POWER | 1ULL << PIN_MIC_POWER,
        .mode = GPIO_MODE_OUTPUT,
    };
    gpio_set_level(PIN_SD_POWER, 0);
    gpio_set_level(PIN_MIC_POWER, 0);
    ESP_ERROR_CHECK(gpio_config(&outputs));
}

// board_t's supplied(): asks the charger chip, which sees any supply. Takes no
// arguments. Returns: true with a supply; false without, or if it didn't answer.
static bool supplied(void)
{
    uint8_t value;
    const esp_err_t err = i2c_device_query(I2C_NUM_1, PIN_CHARGER_SDA, PIN_CHARGER_SCL, SY6974B_ADDRESS,
                                           CHARGER_REG_INPUT, 0, &value, 1);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "charger: %s; assuming battery", esp_err_to_name(err));
        return false;
    }
    return value & CHARGER_BUS_GOOD;
}

// The device.
static const board_t BOARD = {
    .profile = &RETERMINAL_PROFILE,
    .licenses = s_licenses,
    .button_left = PIN_BUTTON_LEFT,
    .button_right = PIN_BUTTON_RIGHT,
    .button_green = PIN_BUTTON_GREEN,
    .led = PIN_LED,
    .battery_enable = PIN_BATTERY_ENABLE,
    .init = init,
    .supplied = supplied,
    .read_indoor = sht4x_read,
    .show = epd_ed2208_show,
};

// Entry point, called by ESP-IDF at power-on and after every deep sleep. Takes
// no arguments. Returns: never.
void app_main(void)
{
    epaper_app_run(&BOARD);
}
