// seeed_studio/reterminal/main/board/board_pins.h
// Purpose:
//   The pins and I2C addresses of the reTerminal E1002, or of the 7.5-inch
//   black-and-white kit (BOARD_XIAO75).
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include "driver/gpio.h"

#if BOARD_XIAO75
// The XIAO ESP32-S3 Plus on Seeed's XIAO ePaper display board, as in the
// board's v1.0 schematic.

// E-paper panel, on its own SPI bus.
#define PIN_EPD_SCK GPIO_NUM_7
#define PIN_EPD_MOSI GPIO_NUM_9
#define PIN_EPD_CS GPIO_NUM_44
#define PIN_EPD_DC GPIO_NUM_10    // low for a command, high for data
#define PIN_EPD_RESET GPIO_NUM_38 // active low
#define PIN_EPD_BUSY GPIO_NUM_4   // low while busy
// Switches on the panel's supply; active high. It's UART0's transmit pin, so the
// console has to be on USB.
#define PIN_EPD_POWER GPIO_NUM_43

// Buttons 1, 2 and 3, all active low and able to wake the chip. Button 3 does
// what the reTerminal's green one does.
#define PIN_BUTTON_LEFT GPIO_NUM_2
#define PIN_BUTTON_RIGHT GPIO_NUM_3
#define PIN_BUTTON_GREEN GPIO_NUM_5

// The XIAO's user LED, active low.
#define PIN_LED GPIO_NUM_21

// Battery voltage: ADC1 channel 0 through a divide-by-two, switched on by PIN_BATTERY_ENABLE.
#define PIN_BATTERY_ENABLE GPIO_NUM_6
#else
// From Zephyr's board files (boards/seeed/reterminal_e1002) and Seeed's wiki.

// E-paper panel, on its own SPI bus.
#define PIN_EPD_SCK GPIO_NUM_7
#define PIN_EPD_MOSI GPIO_NUM_9
#define PIN_EPD_CS GPIO_NUM_10
#define PIN_EPD_DC GPIO_NUM_11   // low for a command, high for data
#define PIN_EPD_RESET GPIO_NUM_12 // active low
#define PIN_EPD_BUSY GPIO_NUM_13 // low while busy

// Buttons, all active low and able to wake the chip. GPIO 5 is left and
// GPIO 4 right, as found on a device; Zephyr's board file has them reversed.
#define PIN_BUTTON_GREEN GPIO_NUM_3
#define PIN_BUTTON_LEFT GPIO_NUM_5
#define PIN_BUTTON_RIGHT GPIO_NUM_4

// Green LED, active low.
#define PIN_LED GPIO_NUM_6

// Battery voltage: ADC1 channel 0 through a divide-by-two, switched on by PIN_BATTERY_ENABLE.
#define PIN_BATTERY_ENABLE GPIO_NUM_21

// Unused parts that are kept switched off. Both are active high.
#define PIN_SD_POWER GPIO_NUM_16
#define PIN_MIC_POWER GPIO_NUM_38

// I2C bus 0: temperature and humidity sensor.
#define PIN_SENSOR_SDA GPIO_NUM_19
#define PIN_SENSOR_SCL GPIO_NUM_20
#define SHT40_ADDRESS 0x44

// I2C bus 1: battery charger.
#define PIN_CHARGER_SDA GPIO_NUM_39
#define PIN_CHARGER_SCL GPIO_NUM_40
#define SY6974B_ADDRESS 0x6B
#endif
