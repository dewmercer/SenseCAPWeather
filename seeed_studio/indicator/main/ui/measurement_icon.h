// seeed_studio/indicator/main/ui/measurement_icon.h
// Purpose:
//   The icon on each measurement's tile.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

// Returns the LV_SYMBOL_* string constant to show on this measurement's
// tile (e.g. LV_SYMBOL_WARNING for UV Index) — a best-effort mapping from
// Measurement.swift's SF Symbol choices onto LVGL's much smaller built-in
// glyph set.
//
// measurement_id: a NUL-terminated SenseCAP measurement_id string. Any
// string is accepted — one with no specific mapping below falls back to
// LV_SYMBOL_LIST. Must not be NULL.
//
// Returns: a non-NULL pointer to a static, NUL-terminated LVGL symbol
// string constant (one of the compiled-in LV_SYMBOL_* glyphs) — never a
// dynamically-allocated or per-call buffer, so callers may hold onto it
// indefinitely.
const char *measurement_icon(const char *measurement_id);
