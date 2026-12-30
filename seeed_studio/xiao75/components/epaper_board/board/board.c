// seeed_studio/xiao75/components/epaper_board/board/board.c
// Purpose:
//   Implementation of board/board.h for the 7.5-inch black-and-white kit.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "board/board.h"

#include "driver/usb_serial_jtag.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// How long a computer on USB is given to show itself after a start, ms.
#define HOST_SETTLE_MS 20

// See board.h. The panel's power (PIN_EPD_POWER) is the panel driver's to switch.
void board_init(void)
{
    // Long enough for the first SOF packets, so the first look at USB is right.
    vTaskDelay(pdMS_TO_TICKS(HOST_SETTLE_MS) + 1);
}

// See board.h. Only sees a computer, not a wall charger.
bool board_supplied(void)
{
    return usb_serial_jtag_is_connected();
}

// See board.h. This board has no sensor.
bool board_read_indoor(float *celsius, float *humidity)
{
    (void)celsius, (void)humidity;
    return false;
}
