// seeed_studio/xiao75/main/main.c
// Purpose:
//   Firmware entry point for the 7.5-inch black-and-white kit: describes the
//   device to the shared app (seeed_studio/shared/epaper_app/) and starts it.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "board/board_pins.h"
#include "board/epd_uc8179.h"
#include "driver/usb_serial_jtag.h"
#include "epaper_app.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "profile.h"

// How long a computer on USB is given to show itself after a start, ms.
#define HOST_SETTLE_MS 20

// ../THIRD_PARTY_LICENSES.txt, embedded with a NUL at the end.
extern const char s_licenses[] asm("_binary_THIRD_PARTY_LICENSES_txt_start");

// board_t's init(). There's nothing to switch off: the panel's driver looks
// after its power. Takes no arguments. Returns: nothing (void).
static void init(void)
{
    // Long enough for the first SOF packets, so the first look at USB is right.
    vTaskDelay(pdMS_TO_TICKS(HOST_SETTLE_MS) + 1);
}

// board_t's supplied(): only a computer shows, not a wall charger. Takes no
// arguments. Returns: true if there is one.
static bool supplied(void)
{
    return usb_serial_jtag_is_connected();
}

// The device. It has no sensor of its own.
static const board_t BOARD = {
    .profile = &XIAO75_PROFILE,
    .licenses = s_licenses,
    .button_left = PIN_BUTTON_LEFT,
    .button_right = PIN_BUTTON_RIGHT,
    .button_green = PIN_BUTTON_GREEN,
    .led = PIN_LED,
    .battery_enable = PIN_BATTERY_ENABLE,
    .init = init,
    .supplied = supplied,
    .read_indoor = NULL,
    .show = epd_uc8179_show,
};

// Entry point, called by ESP-IDF at power-on and after every deep sleep. Takes
// no arguments. Returns: never.
void app_main(void)
{
    epaper_app_run(&BOARD);
}
