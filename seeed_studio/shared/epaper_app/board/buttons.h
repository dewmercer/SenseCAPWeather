// seeed_studio/shared/epaper_app/board/buttons.h
// Purpose:
//   The buttons, three or only one, and the LED.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "board/board.h"

// What a button press asks for.
typedef enum {
    BUTTON_NONE = 0,
    BUTTON_LEFT,
    BUTTON_RIGHT,
    BUTTON_GREEN,
    BUTTON_GREEN_HELD, // held for BUTTON_HOLD_MS
} button_t;

// How long green must be held to start pairing, ms.
#define BUTTON_HOLD_MS 5000

// Starts watching the buttons. If one of them woke the chip, that press is
// queued first. Presses are caught by interrupt, so none is lost during the
// panel's 30-second refresh, and each lights the LED at once.
// Call once at boot. board: has their pins. Returns: nothing (void).
void buttons_init(const board_t *board);

// Takes the next press, waiting for one if necessary. For the green button this
// also waits until it's let go or has been held long enough. On a device with
// only that button, a press that isn't held is BUTTON_RIGHT, and this waits a
// moment for another.
// wait_ms: longest wait for a press; 0 to only check.
// Returns: the press, or BUTTON_NONE.
button_t buttons_next(uint32_t wait_ms);

// Takes the left and right presses waiting, up to any green one, and any that
// follow within a moment, so a run of presses can make one redraw. Doesn't wait
// if there are none. Always 0 on a device with only the green button, whose
// presses buttons_next() must look at. Takes no arguments.
// Returns: pages to move: right presses less left ones.
int buttons_turns(void);

// Waits for a press without taking it.
// wait_ms: longest wait; 0 to only check. Returns: true if one is queued.
bool buttons_wait(uint32_t wait_ms);

// Whether any button is down now. Takes no arguments. Returns: true if so.
bool buttons_any_down(void);

// Switches the LED. on: true to light it. Returns: nothing (void).
void buttons_led(bool on);
