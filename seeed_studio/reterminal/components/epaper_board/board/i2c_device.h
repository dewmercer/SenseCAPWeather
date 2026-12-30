// seeed_studio/reterminal/components/epaper_board/board/i2c_device.h
// Purpose:
//   One-off transfers with a chip that is alone on its I2C bus.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

// Writes a command, waits, then reads the reply. The bus is set up and
// released each time, since these chips are read at most every few seconds.
// port: I2C controller, 0 or 1. sda, scl: its pins. address: 7-bit address.
// command: the one byte to send. wait_ms: pause before reading; 0 for none.
// reply/length: receives the reply; must not be NULL.
// Returns: ESP_OK, or the I2C error.
esp_err_t i2c_device_query(i2c_port_num_t port, gpio_num_t sda, gpio_num_t scl, uint16_t address, uint8_t command,
                           uint32_t wait_ms, uint8_t *reply, size_t length);
