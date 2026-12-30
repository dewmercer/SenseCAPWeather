// seeed_studio/reterminal/main/main.c
// Purpose:
//   Entry point of the firmware for the reTerminal E1002. The application is
//   in seeed_studio/shared/epaper_app, and this display's own part of it is in
//   components/epaper_board.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "epaper_app.h"

// Called by ESP-IDF at power-on and after every deep sleep. Takes no arguments. Returns: never.
void app_main(void)
{
    epaper_app_run();
}
