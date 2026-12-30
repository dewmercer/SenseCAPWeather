// seeed_studio/xiao75/main/board/epd_uc8179.h
// Purpose:
//   The kit's 7.5-inch, 800x480, black-and-white e-paper panel.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdint.h>

#include "esp_err.h"

// Shows a picture, as board_t's show(). Blocks for a few seconds.
// picture: GFX_BYTES bytes in ui/gfx.h's format, reduced to black and white.
// Returns: ESP_OK, ESP_ERR_TIMEOUT if the panel stayed busy, or an SPI error.
esp_err_t epd_uc8179_show(const uint8_t *picture);
