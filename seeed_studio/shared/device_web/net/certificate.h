// seeed_studio/shared/device_web/net/certificate.h
// Purpose:
//   The self-signed certificate for the web settings page.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <time.h>

#include "esp_err.h"

// Most bytes a DER certificate, and a DER private key, take here.
#define CERTIFICATE_MAX 1024
#define CERTIFICATE_KEY_MAX 256

// A certificate and its private key, both DER.
typedef struct {
    uint32_t address;                 // the IPv4 address it's for, in network byte order
    int64_t renew;                    // when to replace it, Unix seconds
    uint16_t length, key_length;      // bytes used below
    uint8_t der[CERTIFICATE_MAX];     // the certificate
    uint8_t key[CERTIFICATE_KEY_MAX]; // its key; never leaves the device
} certificate_t;

// Gets the certificate for an address: the saved one if it's for this address
// and not about to expire, else a new one with a new key, which is saved.
// address: the device's IPv4 address in network byte order. now: Unix seconds;
// the clock must be right, as the certificate carries dates.
// out: receives it. Returns: ESP_OK, or ESP_FAIL if none could be made. Failing
// to save it is only logged.
esp_err_t certificate_get(uint32_t address, time_t now, certificate_t *out);
