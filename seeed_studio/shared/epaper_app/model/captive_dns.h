// seeed_studio/shared/epaper_app/model/captive_dns.h
// Purpose:
//   Answers every DNS question with the device's own address, so that a phone on its
//   network opens the setup page by itself.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stddef.h>
#include <stdint.h>

// Largest DNS message handled, bytes (the classic UDP limit).
#define CAPTIVE_DNS_MAX 512

// Turns a query into its reply, in place. Questions other than for an IPv4
// address get an empty answer.
// packet: CAPTIVE_DNS_MAX bytes, holding the query. length: the query's bytes.
// address: IPv4 address to give, in network byte order.
// Returns: the reply's bytes, or 0 to ignore a message that isn't a plain query.
size_t captive_dns_reply(uint8_t packet[CAPTIVE_DNS_MAX], size_t length, uint32_t address);
