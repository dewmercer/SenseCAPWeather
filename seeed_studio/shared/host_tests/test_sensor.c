// seeed_studio/shared/host_tests/test_sensor.c
// Purpose:
//   Host unit tests for the Indicator's link to its indoor sensors: finding
//   packets in the bytes that arrive.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#include <stdio.h>
#include <string.h>

#include "check.h"
#include "sensor/cobs.h"
#include "sensor/frame_reader.h"

// Packets received by receive().
static int s_packets;
// The last one, and its length in bytes.
static uint8_t s_last[FRAME_READER_MAX];
static size_t s_last_length;

// Counts and keeps a packet. packet, length: as frame_handler_t. Returns: nothing (void).
static void receive(const uint8_t *packet, size_t length)
{
    s_packets++;
    s_last_length = length;
    memcpy(s_last, packet, length);
}

// Encodes a packet as it's sent, with the 0x00 that ends it.
// out: receives it; must have room. packet/length: what to send. Returns: bytes written.
static size_t encode(uint8_t *out, const uint8_t *packet, size_t length)
{
    const cobs_encode_result result = cobs_encode(out, COBS_ENCODE_DST_BUF_LEN_MAX(length), packet, length);
    OK(result.status == COBS_ENCODE_OK);
    out[result.out_len] = 0;
    return result.out_len + 1;
}

// Runs every check. Takes no arguments. Returns: 0 if they all pass, 1 otherwise.
int main(void)
{
    // An indoor temperature of 21.5: the tag, then a float with zeros in it.
    static const uint8_t PACKET[] = {0xB3, 0x00, 0x00, 0xAC, 0x41};
    static const uint8_t OTHER[] = {0xB4, 0x01, 0x02, 0x03, 0x04};
    uint8_t wire[64];
    const size_t first = encode(wire, PACKET, sizeof(PACKET));
    const size_t both = first + encode(wire + first, OTHER, sizeof(OTHER));

    // Two packets in one read.
    static frame_reader_t reader;
    frame_reader_add(&reader, wire, both, receive);
    OK(s_packets == 2 && s_last_length == sizeof(OTHER) && memcmp(s_last, OTHER, sizeof(OTHER)) == 0);

    // One packet split across two reads, at every possible place.
    for (size_t split = 0; split <= first; split++) {
        s_packets = 0;
        frame_reader_add(&reader, wire, split, receive);
        frame_reader_add(&reader, wire + split, first - split, receive);
        OK(s_packets == 1 && s_last_length == sizeof(PACKET) && memcmp(s_last, PACKET, sizeof(PACKET)) == 0);
    }

    // Joining part-way through a packet loses only that one.
    s_packets = 0;
    memset(&reader, 0, sizeof(reader));
    frame_reader_add(&reader, wire + 3, both - 3, receive);
    OK(s_last_length == sizeof(OTHER) && memcmp(s_last, OTHER, sizeof(OTHER)) == 0);

    // Noise longer than any packet is dropped whole, and the next packet still arrives.
    uint8_t noise[3 * FRAME_READER_MAX];
    memset(noise, 0x01, sizeof(noise));
    s_packets = 0;
    frame_reader_add(&reader, noise, sizeof(noise), receive);
    frame_reader_add(&reader, (const uint8_t[]){0, 0, 0}, 3, receive);
    OK(s_packets == 0);
    frame_reader_add(&reader, wire, first, receive);
    OK(s_packets == 1 && s_last_length == sizeof(PACKET));

    return finish("sensor");
}
