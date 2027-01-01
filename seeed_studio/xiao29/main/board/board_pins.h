// seeed_studio/xiao29/main/board/board_pins.h
// Purpose:
//   The pins of the 2.9-inch four-colour display.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include "driver/gpio.h"

// The XIAO ESP32-S3 Plus on Seeed's ePaper Driver Board for XIAO, as in the
// board's v1.0 schematic. Seeed's similar ePaper Breakout Board has BUSY on D5
// (GPIO 6) instead.

// E-paper panel, on its own SPI bus. Its supply is always on.
#define PIN_EPD_SCK GPIO_NUM_7   // D8
#define PIN_EPD_MOSI GPIO_NUM_9  // D10
#define PIN_EPD_CS GPIO_NUM_2    // D1
#define PIN_EPD_DC GPIO_NUM_4    // D3; low for a command, high for data
#define PIN_EPD_RESET GPIO_NUM_1 // D0; active low
#define PIN_EPD_BUSY GPIO_NUM_3  // D2; low while busy

// The XIAO's BOOT button, the only one, active low. Held during a reset it
// starts the chip's own loader instead of this firmware.
#define PIN_BUTTON GPIO_NUM_0

// The XIAO's user LED, active low.
#define PIN_LED GPIO_NUM_21
