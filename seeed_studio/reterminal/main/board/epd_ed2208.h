// seeed_studio/reterminal/main/board/epd_ed2208.h
// Purpose:
//   The reTerminal's 7.3-inch, 800x480, six-colour e-paper panel.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdint.h>

#include "esp_err.h"

// Shows a picture, as board_t's show(). Blocks for 25-30 s.
// picture: GFX_BYTES bytes in ui/gfx.h's format.
// Returns: ESP_OK, ESP_ERR_TIMEOUT if the panel stayed busy, or an SPI error.
esp_err_t epd_ed2208_show(const uint8_t *picture);
