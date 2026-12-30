// seeed_studio/indicator/main/sensor/frame_reader.h
// Purpose:
//   Finds the RP2040's packets in the bytes that arrive from it.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Longest encoded packet kept, in bytes without the 0x00 that ends it. The ones
// this app reads are 6: a tag and a float, plus one byte from the encoding.
#define FRAME_READER_MAX 64

// What has arrived of the current packet. All zero to start with.
typedef struct {
    uint8_t bytes[FRAME_READER_MAX];
    size_t length; // bytes kept, 0..FRAME_READER_MAX
    bool too_long; // more have arrived than fit, so this one will be dropped
} frame_reader_t;

// Called with each decoded packet. packet: valid only during the call.
// length: its bytes, 1..FRAME_READER_MAX - 1.
typedef void (*frame_handler_t)(const uint8_t *packet, size_t length);

// Takes the bytes of one read. A packet can be split between reads: the part
// that has arrived is kept for the next call. Damaged ones are dropped.
// reader: kept by the caller between calls. bytes/count: what was read.
// handler: receives every packet that is now complete. Returns: nothing (void).
void frame_reader_add(frame_reader_t *reader, const uint8_t *bytes, size_t count, frame_handler_t handler);
