// reterminal/main/board/epd_ed2208.h
// Purpose:
//   The 7.3-inch, 800x480, six-colour e-paper panel.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdint.h>

#include "esp_err.h"

// Shows a picture: wakes the panel, sends it, refreshes and puts the panel back
// to sleep. Blocks for the whole refresh, 25-30 s. The picture then stays up
// without power.
// picture: GFX_BYTES bytes in gfx.h's format, which is the panel's own.
// Returns: ESP_OK, ESP_ERR_TIMEOUT if the panel stayed busy, or an SPI error.
esp_err_t epd_show(const uint8_t *picture);
