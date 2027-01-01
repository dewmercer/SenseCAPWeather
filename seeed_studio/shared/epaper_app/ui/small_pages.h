// seeed_studio/shared/epaper_app/ui/small_pages.h
// Purpose:
//   The pages, notices and setup screen for a screen of about 296x128 pixels.
//   ui/pages.c calls these in place of the full ones.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include "ui/pages.h"

// Each clears gfx's current picture and draws it all, and matches the function
// of ui/pages.h it stands in for. Returns: nothing (void).

// pages_draw(). page: one from page_order_small(), or PAGE_ABOUT. PAGE_STATION
// shows the readings that don't fit on the Dashboard.
void small_pages_draw(page_t page, const snapshot_t *s, const page_context_t *c);

// pages_draw_notice().
void small_pages_draw_notice(const char *heading, const char *text);

// pages_draw_setup(). Leaves out the heading and the phone app.
void small_pages_draw_setup(const setup_context_t *c);
