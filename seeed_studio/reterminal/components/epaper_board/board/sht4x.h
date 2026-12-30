// seeed_studio/reterminal/components/epaper_board/board/sht4x.h
// Purpose:
//   The onboard SHT40 temperature and humidity sensor.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>

// Takes one high-precision measurement; blocks for about 20 ms. Call it before
// Wi-Fi starts, which warms the board.
// celsius, humidity: receive °C and 0-100 %; must not be NULL.
// Returns: false if the sensor didn't answer or a checksum was wrong.
bool sht4x_read(float *celsius, float *humidity);
