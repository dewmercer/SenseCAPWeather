// seeed_studio/xiao29/main/board/epd_jd79661.h
// Purpose:
//   The 2.9-inch, 296x128, black, white, yellow and red e-paper panel.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdint.h>

#include "esp_err.h"

// Shows a picture, as board_t's show(). Blocks for about 25 seconds.
// picture: 296x128 pixels in ui/gfx.h's format; blue and green print black.
// Returns: ESP_OK, ESP_ERR_TIMEOUT if the panel stayed busy, or an SPI error.
esp_err_t epd_jd79661_show(const uint8_t *picture);
