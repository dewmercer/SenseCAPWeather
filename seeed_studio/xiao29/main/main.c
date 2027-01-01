// seeed_studio/xiao29/main/main.c
// Purpose:
//   Firmware entry point for the 2.9-inch four-colour display: describes the
//   device to the shared app (seeed_studio/shared/epaper_app/) and starts it.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "board/board_pins.h"
#include "board/epd_jd79661.h"
#include "epaper_app.h"
#include "profile.h"

// ../THIRD_PARTY_LICENSES.txt, embedded with a NUL at the end.
extern const char s_licenses[] asm("_binary_THIRD_PARTY_LICENSES_txt_start");

// board_t's init(). There's nothing to set up: the screen's driver does its own.
// Takes no arguments. Returns: nothing (void).
static void init(void)
{
}

// board_t's supplied(). The board can't tell a battery from a charger, and this
// firmware is only for USB power so far. Takes no arguments. Returns: true.
static bool supplied(void)
{
    return true;
}

// The device. It has one button, and no sensor of its own.
static const board_t BOARD = {
    .profile = &XIAO29_PROFILE,
    .licenses = s_licenses,
    .button_left = GPIO_NUM_NC,
    .button_right = GPIO_NUM_NC,
    .button_green = PIN_BUTTON,
    .led = PIN_LED,
    .battery_enable = GPIO_NUM_NC,
    .init = init,
    .supplied = supplied,
    .read_indoor = NULL,
    .show = epd_jd79661_show,
};

// Entry point, called by ESP-IDF at power-on. Takes no arguments. Returns: never.
void app_main(void)
{
    epaper_app_run(&BOARD);
}
