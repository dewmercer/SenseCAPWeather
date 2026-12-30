// seeed_studio/shared/epaper_app/host_tests/stub/esp_err.h
// Purpose:
//   Host stand-in for ESP-IDF's esp_err.h: just the types and codes the shared headers name.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once
// ESP-IDF's error type; ESP_OK (0) means success.
typedef int esp_err_t;
// Success.
#define ESP_OK 0
