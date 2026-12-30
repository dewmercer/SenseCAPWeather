// seeed_studio/indicator/main/sensor/frame_reader.c
// Purpose:
//   Implementation of sensor/frame_reader.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "frame_reader.h"
#include "cobs.h"

// See frame_reader.h.
void frame_reader_add(frame_reader_t *reader, const uint8_t *bytes, size_t count, frame_handler_t handler)
{
    for (size_t i = 0; i < count; i++) {
        if (bytes[i] != 0) {
            if (reader->length < FRAME_READER_MAX) reader->bytes[reader->length++] = bytes[i];
            else reader->too_long = true;
            continue;
        }
        uint8_t packet[FRAME_READER_MAX];
        if (reader->length > 0 && !reader->too_long) {
            const cobs_decode_result decoded = cobs_decode(packet, sizeof(packet), reader->bytes, reader->length);
            if (decoded.status == COBS_DECODE_OK && decoded.out_len > 0) handler(packet, decoded.out_len);
        }
        reader->length = 0;
        reader->too_long = false;
    }
}
