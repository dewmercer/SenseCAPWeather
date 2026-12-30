// seeed_studio/shared/epaper_app/model/captive_dns.c
// Purpose:
//   Implementation of model/captive_dns.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "model/captive_dns.h"

#include <stdbool.h>
#include <string.h>

// Bytes in a DNS header, and in the answer added after the question.
#define HEADER 12
#define ANSWER 16

// See captive_dns.h.
size_t captive_dns_reply(uint8_t packet[CAPTIVE_DNS_MAX], size_t length, uint32_t address)
{
    // Exactly one question, in a standard query (response bit and opcode clear).
    if (length < HEADER || length > CAPTIVE_DNS_MAX || (packet[2] & 0xF8) != 0 || packet[4] != 0 || packet[5] != 1) return 0;
    size_t end = HEADER;
    while (end < length && packet[end] != 0) {
        if (packet[end] > 63) return 0; // compressed, which a question never is
        end += packet[end] + 1U;
    }
    end += 5; // the name's final 0, the type and the class
    if (end > length || end + ANSWER > CAPTIVE_DNS_MAX) return 0;
    const bool ipv4 = packet[end - 4] == 0 && packet[end - 3] == 1 && packet[end - 2] == 0 && packet[end - 1] == 1;

    packet[2] = (uint8_t)(0x84 | (packet[2] & 1)); // an authoritative response; "recursion desired" is copied
    packet[3] = 0x80;                              // recursion available, no error
    memset(packet + 6, 0, 6);                      // no answers or other records, until below
    if (!ipv4) return end;
    packet[7] = 1;
    // The question's name, type A, class IN, 0 seconds to live, 4 bytes.
    static const uint8_t FIELDS[ANSWER - 4] = {0xC0, HEADER, 0, 1, 0, 1, 0, 0, 0, 0, 0, 4};
    memcpy(packet + end, FIELDS, sizeof(FIELDS));
    memcpy(packet + end + sizeof(FIELDS), &address, 4);
    return end + ANSWER;
}
