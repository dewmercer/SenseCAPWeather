// seeed_studio/indicator/main/ui/manual_entry_screen.h
// Purpose:
//   Interface to the on-screen Wi-Fi and SenseCAP credential entry wizard.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

// Full-screen, on-device credential entry — the second of this app's two
// provisioning mechanisms (see net/provisioning.h for the first, BLE
// pairing). A step-by-step wizard (one field at a time, with Back/Next
// buttons and an `lv_keyboard`) rather than one scrollable form with a
// keyboard docked below it — this device's 480x480 screen has no room
// for five text fields plus a usable on-screen keyboard simultaneously.
// Requested directly, as one of three candidate mechanisms for "a way to
// configure the indicator to get WiFi creds, EUI, etc onto the device"
// (the third, reading a config file from an SD card, was ruled out —
// this exact hardware has no SD interface wired up at all).
//
// Collects, in order: Wi-Fi SSID, Wi-Fi Password (may be left blank for
// an open network), SenseCAP Device EUI, SenseCAP Application ID, and
// SenseCAP API Key. On the final step's "Submit" it shows "Connecting…" and
// hands them to the caller, which tries them out and saves them only if they
// work, or calls manual_entry_screen_show_failed(). This file only collects
// text: it touches neither the Wi-Fi nor the flash.

#include "storage/credentials_store.h"

// What the user entered. Every string is NUL-terminated.
typedef struct {
    char ssid[33];     // Wi-Fi network name, 1-32 bytes
    char password[65]; // its password, up to 64 bytes; empty for an open network
    sensecap_credentials_t credentials; // the station and SenseCAP API access
} manual_entry_t;

// Called on the LVGL task when the user submits, so it mustn't wait for
// anything. entry: stays valid and unchanged until this screen is next shown.
typedef void (*manual_entry_complete_cb_t)(const manual_entry_t *entry);
// Called if the user backs out of the very first step (Wi-Fi SSID)
// instead of continuing — the caller should typically return to
// ui/provisioning_choice_screen.h.
typedef void (*manual_entry_cancel_cb_t)(void);

// Creates and loads this screen, starting at the first step (Wi-Fi
// SSID).
// on_complete: called once all five fields are collected; must not be NULL.
// on_cancel: called if the user taps Back on the very first step; must
// not be NULL.
// Returns: nothing (void). Must be called from the LVGL task, or with
// display_lvgl_lock() held — it creates LVGL objects directly, with no
// locking of its own.
void manual_entry_screen_show(manual_entry_complete_cb_t on_complete, manual_entry_cancel_cb_t on_cancel);

// Goes back to the first step after the network entered couldn't be joined,
// saying so and keeping everything entered. Call only after on_complete, with
// display_lvgl_lock() held. Takes no arguments. Returns: nothing (void).
void manual_entry_screen_show_failed(void);
