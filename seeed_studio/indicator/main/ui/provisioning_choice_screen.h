// seeed_studio/indicator/main/ui/provisioning_choice_screen.h
// Purpose:
//   Interface to the first-run screen that picks a provisioning method.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

// Full-screen setup chooser shown at boot whenever this device isn't
// fully provisioned yet (see net/provisioning.h's
// provisioning_is_complete()) — three buttons, "Scan QR Codes", "Pair
// with Phone" and "Enter Manually," each leading to one of this app's
// credential-provisioning mechanisms (net/web_setup.h's web page,
// net/provisioning.h's BLE pairing, or ui/manual_entry_screen.h's
// on-screen form). Requested directly: a way
// to get "WiFi creds, EUI, etc" onto the device, offering multiple
// mechanisms and asking which one to use. An SD card isn't one of them: this exact hardware's board descriptor has no SD interface
// wired up at all (see net/provisioning.h's own doc comment for the
// full reasoning).

// Called when "Scan QR Codes" is tapped.
typedef void (*provisioning_choice_qr_cb_t)(void);
// Called when "Pair with Phone" is tapped.
typedef void (*provisioning_choice_pair_cb_t)(void);
// Called when "Enter Manually" is tapped.
typedef void (*provisioning_choice_manual_cb_t)(void);

// Creates and loads this screen. There is no Back button — this screen
// only ever appears when there's nowhere else to go back to yet (no
// dashboard exists until provisioning finishes).
//
// on_qr: called when "Scan QR Codes" is tapped; must not be NULL. The button
// is disabled first, as the next screen takes a few seconds.
// on_pair: called when "Pair with Phone" is tapped; must not be NULL.
// Typically net/provisioning.h's provisioning_start_ble(), wrapped in
// whatever setup.c needs to do once BLE provisioning eventually
// completes (see setup.c's own on_ble_provisioning_complete()).
// on_manual: called when "Enter Manually" is tapped; must not be NULL.
// Typically ui/manual_entry_screen.h's manual_entry_screen_show().
// Returns: nothing (void). Must be called from the LVGL task, or with
// display_lvgl_lock() held — it creates LVGL objects directly, with no
// locking of its own.
void provisioning_choice_screen_show(provisioning_choice_qr_cb_t on_qr, provisioning_choice_pair_cb_t on_pair,
                                     provisioning_choice_manual_cb_t on_manual);
