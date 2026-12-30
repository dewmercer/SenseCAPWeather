// seeed_studio/shared/epaper_app/net/station_check.h
// Purpose:
//   Saves a SenseCAP station's details once SenseCAP has accepted them.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include "storage/credentials_store.h"

// What became of the details.
typedef enum {
    STATION_SAVED,
    STATION_REFUSED,     // SenseCAP answered with an error
    STATION_UNREACHABLE, // no usable answer from SenseCAP
    STATION_NOT_STORED,  // accepted, but the device couldn't save them
} station_check_t;

// Asks SenseCAP for the station's readings and saves the details if it gives
// them; otherwise the saved ones stay. Needs Wi-Fi, about 6 KB of stack and up
// to 15 seconds or so. station: the details. Returns: as above.
station_check_t station_check_and_save(const sensecap_credentials_t *station);
