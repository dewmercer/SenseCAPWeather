// seeed_studio/shared/epaper_app/board/board.h
// Purpose:
//   What the app needs to know about the device it runs on. Each firmware
//   describes its own in a board_t and passes it to epaper_app_run().
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "esp_err.h"
#include "model/board_profile.h"

// One device. Every member must be set, except as noted.
typedef struct {
    const board_profile_t *profile; // what the user sees of it
    const char *licenses;           // the text of its THIRD_PARTY_LICENSES.txt

    // The buttons: active low, and able to wake the chip (GPIO 0-21). Green, or
    // the button that takes its place, refreshes, and starts setup when held. A
    // device with only one has GPIO_NUM_NC for left and right; its button then
    // turns to the next page instead of refreshing.
    gpio_num_t button_left, button_right, button_green;
    gpio_num_t led;            // active low
    // High to connect the battery to ADC1 channel 0, through a divide-by-two.
    // GPIO_NUM_NC if the battery can't be measured.
    gpio_num_t battery_enable;

    // Sets up what only this device has, and switches off what isn't used. Called
    // once at start-up, first of all. Returns: nothing (void).
    void (*init)(void);

    // Whether power is known to be connected.
    // Returns: true if it is; false on battery or if unknown.
    bool (*supplied)(void);

    // Measures the air around the device, called before Wi-Fi warms it. celsius,
    // humidity: receive degrees C and 0-100 %. Returns: false if it couldn't.
    // NULL if the device has no sensor.
    bool (*read_indoor)(float *celsius, float *humidity);

    // Shows a picture: wakes the panel, sends it, refreshes and puts the panel
    // back to sleep, blocking for the whole refresh. The picture then stays up
    // without power. picture: gfx_bytes() bytes in ui/gfx.h's format.
    // Returns: ESP_OK, ESP_ERR_TIMEOUT if the panel stayed busy, or an SPI error.
    esp_err_t (*show)(const uint8_t *picture);
} board_t;
