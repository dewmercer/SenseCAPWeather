// seeed_studio/shared/epaper_app/ui/pages.c
// Purpose:
//   Implementation of ui/pages.h: the shared header and the notices.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "ui/pages.h"

#include <stdio.h>

#include "format/i18n.h"
#include "model/page_order.h"
#include "ui/gfx.h"
#include "ui/small_pages.h"
#include "ui/text_format.h"

// Height of the header, rule included, pixels.
#define HEADER_HEIGHT 40
// Position of the page dots: the first one's centre, and the distance between them, pixels.
#define DOT_STEP 24
#define DOT_FIRST (GFX_WIDTH / 2 - (PAGE_COUNT - 1) * DOT_STEP / 2)
// English page titles, in page_t order.
static const char *const TITLES[PAGE_COUNT] = {"Dashboard", "Forecast", "Charts", "Station", "About"};

_Static_assert(PAGE_ABOUT == PAGE_ORDER_COUNT, "every page but About can be moved");
_Static_assert(PAGE_DASHBOARD == 0 && PAGE_FORECAST == 1 && PAGE_STATION == 3, "page_order_small() goes by these numbers");

// Whether the picture being drawn is for a small screen. Takes no arguments. Returns: true if so.
static bool small(void)
{
    return gfx_width() < BOARD_PROFILE_FULL_WIDTH;
}

// See pages.h.
const char *pages_title(page_t page)
{
    return tr(TITLES[page]);
}

// Draws a battery symbol. x, y: its top left corner. percent: 0-100. Returns: nothing (void).
static void battery(int x, int y, int percent)
{
    gfx_rect(x, y, 30, 15, INK_BLACK);
    gfx_rect(x + 30, y + 4, 3, 7, INK_BLACK);
    gfx_rect(x + 2, y + 2, 26, 11, INK_WHITE);
    gfx_rect(x + 3, y + 3, percent * 24 / 100, 9, percent < 15 ? INK_RED : INK_BLACK);
}

// See pages.h.
void pages_draw(page_t page, const snapshot_t *s, const page_context_t *c)
{
    if (small()) {
        small_pages_draw(page, s, c);
        return;
    }
    gfx_clear(INK_WHITE);
    gfx_text(12, 28, &FONT_24, INK_BLACK, ALIGN_LEFT, pages_title(page));
    for (int i = 0; i < PAGE_COUNT; i++) { // which page of how many
        gfx_disc(DOT_FIRST + i * DOT_STEP, 20, 6, INK_BLACK);
        if (i != c->position) gfx_disc(DOT_FIRST + i * DOT_STEP, 20, 4, INK_WHITE);
    }
    int x = GFX_WIDTH - 12;
    char text[64], when[40];
    if (c->battery_percent >= 0 && (!c->usb || c->always_on)) {
        battery(x - 33, 12, c->battery_percent);
        snprintf(text, sizeof(text), "%d%%", c->battery_percent);
        gfx_text(x - 39, 26, &FONT_18, INK_BLACK, ALIGN_RIGHT, text);
        x -= 39 + gfx_text_width(&FONT_18, text) + 16;
    }
    // About shows no readings. Without the time its picture stays the same, which
    // also spares it needless redraws.
    if (s->reading_time > 0 && page != PAGE_ABOUT) {
        text_when(s->reading_time, c->now, s->utc_offset_s, when, sizeof(when));
        snprintf(text, sizeof(text), tr("As of %s"), when);
        gfx_text(x, 26, &FONT_18, INK_BLACK, ALIGN_RIGHT, text);
    }
    gfx_rect(0, HEADER_HEIGHT - 2, GFX_WIDTH, 2, INK_BLACK);
    switch (page) {
    case PAGE_FORECAST: page_forecast_draw(HEADER_HEIGHT, s, c); break;
    case PAGE_CHARTS: page_charts_draw(HEADER_HEIGHT, s, c); break;
    case PAGE_STATION: page_station_draw(HEADER_HEIGHT, s, c); break;
    case PAGE_ABOUT: page_about_draw(HEADER_HEIGHT, s, c); break;
    default: page_dashboard_draw(HEADER_HEIGHT, s, c); break;
    }
}

// See pages.h.
void pages_draw_notice(const char *heading, const char *text)
{
    if (small()) {
        small_pages_draw_notice(heading, text);
        return;
    }
    gfx_clear(INK_WHITE);
    int lines = gfx_text_wrap(GFX_WIDTH / 2, 170, 700, 2, &FONT_36, INK_BLACK, ALIGN_CENTER, heading);
    gfx_text_wrap(GFX_WIDTH / 2, 190 + lines * FONT_36.line_height, 640, 6, &FONT_24, INK_BLACK, ALIGN_CENTER, text);
}
