// seeed_studio/shared/epaper_app/ui/banners.h
// Purpose:
//   Which notices the Dashboard shows across its top, for either size of screen.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include "ui/gfx.h"
#include "ui/pages.h"

// One notice.
typedef struct {
    ink_t fill;     // its background: black, red or yellow
    char text[192]; // in the current language
} banner_t;

// The ink for a notice's text. fill: its background. Returns: one that shows up on it.
static inline ink_t banner_text_ink(ink_t fill)
{
    return fill == INK_YELLOW ? INK_BLACK : INK_WHITE;
}

// Chooses the notices, most important first: lost connection, alerts, station
// warnings. s: the data. c: device state. max: most to choose, 1 or more.
// out: receives up to max of them. Returns: how many.
int banners_choose(const snapshot_t *s, const page_context_t *c, int max, banner_t *out);
