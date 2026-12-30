// seeed_studio/shared/epaper_app/board/epd.h
// Purpose:
//   The 800x480 e-paper panel: the reTerminal's six-colour one (epd_ed2208.c) or
//   the 7.5-inch black-and-white kit's (epd_uc8179.c), in each project's epaper_board component.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdint.h>

#include "esp_err.h"

// Shows a picture: wakes the panel, sends it, refreshes and puts the panel back
// to sleep. Blocks for the whole refresh: 25-30 s in colour, a few seconds in
// black and white. The picture then stays up without power.
// picture: GFX_BYTES bytes in gfx.h's format.
// Returns: ESP_OK, ESP_ERR_TIMEOUT if the panel stayed busy, or an SPI error.
esp_err_t epd_show(const uint8_t *picture);
