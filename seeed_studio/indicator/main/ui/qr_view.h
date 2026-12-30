// seeed_studio/indicator/main/ui/qr_view.h
// Purpose:
//   A QR code on the screen.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include "lvgl.h"

// Adds a QR code with the white margin that cameras need, whatever the theme.
// parent: its container; must not be NULL. size: width and height with the
// margin, pixels; at least 100. text: what it holds; at most 100 bytes.
// Returns: the object. Call from the LVGL task, or with display_lvgl_lock() held.
lv_obj_t *qr_view_create(lv_obj_t *parent, lv_coord_t size, const char *text);

// Changes what it holds. view: from qr_view_create(). text: as there. Returns: nothing (void).
void qr_view_set(lv_obj_t *view, const char *text);
