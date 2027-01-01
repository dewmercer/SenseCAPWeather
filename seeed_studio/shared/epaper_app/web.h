// seeed_studio/shared/epaper_app/web.h
// Purpose:
//   The e-paper displays' part of the web pages (net/web_server.h).
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include "board/board.h"
#include "esp_err.h"

// Prepares the web pages. Call once, before anything else of theirs.
// board: must stay valid. Returns: nothing (void).
void web_init(const board_t *board);

// Keeps a copy of the picture on the panel for the web page. picture: gfx_bytes()
// bytes. Returns: nothing (void).
void web_set_picture(const uint8_t *picture);

// Saves the page order chosen on the setup page, for web_setup_try().
// Takes no arguments. Returns: ESP_OK or the NVS error.
esp_err_t web_save_setup(void);
