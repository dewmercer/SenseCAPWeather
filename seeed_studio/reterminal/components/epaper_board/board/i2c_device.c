// seeed_studio/reterminal/components/epaper_board/board/i2c_device.c
// Purpose:
//   Implementation of board/i2c_device.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "board/i2c_device.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// Bus speed, Hz; both chips allow 400 kHz, and 100 kHz is ample.
#define BUS_HZ 100000
// Longest one transfer may take, ms.
#define TRANSFER_TIMEOUT_MS 50

// See i2c_device.h.
esp_err_t i2c_device_query(i2c_port_num_t port, gpio_num_t sda, gpio_num_t scl, uint16_t address, uint8_t command,
                           uint32_t wait_ms, uint8_t *reply, size_t length)
{
    const i2c_master_bus_config_t bus_config = {
        .i2c_port = port,
        .sda_io_num = sda,
        .scl_io_num = scl,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    const i2c_device_config_t device_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = address,
        .scl_speed_hz = BUS_HZ,
    };
    i2c_master_bus_handle_t bus;
    esp_err_t err = i2c_new_master_bus(&bus_config, &bus);
    if (err != ESP_OK) return err;
    i2c_master_dev_handle_t device;
    err = i2c_master_bus_add_device(bus, &device_config, &device);
    if (err == ESP_OK) {
        if (wait_ms > 0) {
            err = i2c_master_transmit(device, &command, 1, TRANSFER_TIMEOUT_MS);
            vTaskDelay(pdMS_TO_TICKS(wait_ms) + 1);
            if (err == ESP_OK) err = i2c_master_receive(device, reply, length, TRANSFER_TIMEOUT_MS);
        } else {
            err = i2c_master_transmit_receive(device, &command, 1, reply, length, TRANSFER_TIMEOUT_MS);
        }
        i2c_master_bus_rm_device(device);
    }
    i2c_del_master_bus(bus);
    return err;
}
