// seeed_studio/shared/epaper_app/model/sensor_math.h
// Purpose:
//   Turns raw battery and SHT40 readings into figures.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stdint.h>

// Battery level from its voltage, by a typical lithium-polymer discharge
// curve. Only a rough guide, and it reads high while charging.
// millivolts: at the battery.
// Returns: 0-100, or -1 below 2500 mV (no battery, or a failed reading).
int battery_percent(int millivolts);

// Decodes an SHT40 measurement.
// raw: the six bytes the sensor sends: temperature, CRC, humidity, CRC.
// celsius, humidity: receive °C and 0-100 %; must not be NULL.
// Returns: false (outputs untouched) if either checksum is wrong.
bool sht4x_decode(const uint8_t raw[6], float *celsius, float *humidity);
