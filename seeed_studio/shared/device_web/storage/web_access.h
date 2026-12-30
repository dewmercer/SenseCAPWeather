// seeed_studio/shared/device_web/storage/web_access.h
// Purpose:
//   Saves what lets someone in to the web pages: the PIN, and the password of the
//   device's own setup network.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>

#include "esp_err.h"
#include "model/web_form.h"

// Reads the web page's PIN, first making up a random one if there is none.
// out: receives it. own: whether the user set it. Returns: ESP_OK or the NVS error.
esp_err_t web_access_pin(char out[WEB_PIN_DIGITS + 1], bool *own);

// Saves the user's own PIN. pin: WEB_PIN_DIGITS digits. Returns: ESP_OK or the NVS error.
esp_err_t web_access_save_pin(const char *pin);

// Reads the password of the device's own setup network, first making up a random
// one if there is none. Call with the radio on, which is what makes it random.
// out: receives SETUP_PASSWORD_LENGTH lower-case letters and digits.
// Returns: ESP_OK or the NVS error.
esp_err_t web_access_setup_password(char out[SETUP_PASSWORD_LENGTH + 1]);

// Forgets the PIN, so that a new random one is made up when it's next needed.
// Takes no arguments. Returns: ESP_OK or the NVS error.
esp_err_t web_access_reset_pin(void);
