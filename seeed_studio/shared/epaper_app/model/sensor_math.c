// seeed_studio/shared/epaper_app/model/sensor_math.c
// Purpose:
//   Implementation of model/sensor_math.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "model/sensor_math.h"

// Below this the reading can't be a battery, mV.
#define BATTERY_PRESENT_MV 2500

// See sensor_math.h.
int battery_percent(int millivolts)
{
    // Resting voltage against charge, falling. Straight lines in between.
    static const struct {
        int mv;      // battery voltage
        int percent; // charge left
    } CURVE[] = {{4200, 100}, {4060, 90}, {3980, 80}, {3920, 70}, {3870, 60}, {3820, 50},
                 {3790, 40},  {3770, 30}, {3740, 20}, {3680, 10}, {3450, 5},  {3000, 0}};
    if (millivolts < BATTERY_PRESENT_MV) return -1;
    if (millivolts >= CURVE[0].mv) return 100;
    for (unsigned i = 1; i < sizeof(CURVE) / sizeof(CURVE[0]); i++) {
        if (millivolts < CURVE[i].mv) continue;
        return CURVE[i].percent + (millivolts - CURVE[i].mv) * (CURVE[i - 1].percent - CURVE[i].percent) /
                                      (CURVE[i - 1].mv - CURVE[i].mv);
    }
    return 0;
}

// Sensirion's CRC-8 (polynomial 0x31, start 0xFF) of two bytes.
// data: two bytes. Returns: the checksum.
static uint8_t crc8(const uint8_t *data)
{
    uint8_t crc = 0xFF;
    for (int i = 0; i < 2; i++) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++) crc = (uint8_t)(crc & 0x80 ? (crc << 1) ^ 0x31 : crc << 1);
    }
    return crc;
}

// See sensor_math.h. The formulas are from the SHT4x datasheet.
bool sht4x_decode(const uint8_t raw[6], float *celsius, float *humidity)
{
    if (crc8(raw) != raw[2] || crc8(raw + 3) != raw[5]) return false;
    *celsius = -45.0f + 175.0f * (float)(raw[0] << 8 | raw[1]) / 65535.0f;
    float rh = -6.0f + 125.0f * (float)(raw[3] << 8 | raw[4]) / 65535.0f;
    *humidity = rh < 0 ? 0 : rh > 100 ? 100 : rh;
    return true;
}
