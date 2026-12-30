// seeed_studio/indicator/main/ui/symbols.h
// Purpose:
//   The LVGL symbols that stand for each measurement.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

// Finds the symbol for a measurement's tile: a best-effort match, as LVGL's
// built-in set is much smaller than the SF Symbols the iPhone app uses.
// measurement_id: a NUL-terminated SenseCAP measurement_id string. Any
// string is accepted. Must not be NULL.
// Returns: a static, NUL-terminated LV_SYMBOL_* string, never NULL.
const char *symbol_for_measurement(const char *measurement_id);
