// seeed_studio/shared/epaper_app/ui/page_charts.c
// Purpose:
//   The Charts page: 24 hours of the one to four measurements the user chose.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include <math.h>
#include <stdio.h>

#include "format/i18n.h"
#include "format/unit_preferences.h"
#include "ui/gfx.h"
#include "ui/pages.h"
#include "ui/text_format.h"

// Space left of the plot for the axis labels, pixels.
#define AXIS_WIDTH 62
// Longest run of missing points a line is still drawn across: one hour.
#define MAX_BRIDGE 4
// Height of the row of arrows under the wind chart, pixels.
#define ARROW_STRIP 24
// Pi; not guaranteed by strict C11's math.h.
#define PI 3.14159265358979

// Draws an arrow. cx, cy: centre. degrees: clockwise from up. Returns: nothing (void).
static void arrow(int cx, int cy, double degrees, ink_t ink)
{
    // Pointing up, relative to the centre.
    static const float SHAPE[] = {0, -10, 6, -1, 1.5f, -1, 1.5f, 9, -1.5f, 9, -1.5f, -1, -6, -1};
    float xy[14];
    const float c = (float)cos(degrees * PI / 180), s = (float)sin(degrees * PI / 180);
    for (int i = 0; i < 7; i++) {
        xy[2 * i] = (float)cx + SHAPE[2 * i] * c - SHAPE[2 * i + 1] * s;
        xy[2 * i + 1] = (float)cy + SHAPE[2 * i] * s + SHAPE[2 * i + 1] * c;
    }
    gfx_polygon(xy, 7, ink);
}

// Draws one chart.
// x, y, w, h: its area. title: English. id/raw_unit: the measurement, for units.
// series: the data. ink: line colour. from_zero: start the axis at 0 and fill
// under the line (rain). min_span: least height of the axis, raw units, so a
// steady reading doesn't look dramatic. s: for the time labels.
// Returns: nothing (void).
static void chart(int x, int y, int w, int h, const char *title, const char *id, const char *raw_unit,
                  const snapshot_series_t *series, ink_t ink, bool from_zero, double min_span, const snapshot_t *s)
{
    gfx_text_fit(x, y + 18, w / 2 + 40, &FONT_18, INK_BLACK, ALIGN_LEFT, tr(title));
    const int left = x + AXIS_WIDTH, top = y + 30, width = w - AXIS_WIDTH, height = h - 50;
    double low = 0, high = 0, v, last = 0;
    int points = 0;
    for (int i = 0; i < SNAPSHOT_SERIES_POINTS; i++) {
        if (!snapshot_series_value(series, i, &v)) continue;
        if (points == 0 || v < low) low = v;
        if (points == 0 || v > high) high = v;
        last = v;
        points++;
    }
    if (points == 0) {
        gfx_text_wrap(x + w / 2, top + height / 2, w - 20, 2, &FONT_15, INK_BLACK, ALIGN_CENTER,
                      tr("No data available for this range."));
        return;
    }
    char text[48];
    text_value_unit(id, last, raw_unit, text, sizeof(text));
    gfx_text(x + w, y + 18, &FONT_18, INK_BLACK, ALIGN_RIGHT, text);

    if (from_zero) low = 0;
    if (high - low < min_span) {
        double grow = min_span - (high - low);
        if (!from_zero) low -= grow / 2;
        high = low + min_span;
    }
    for (int i = 0; i <= 2; i++) {
        int gy = top + height * i / 2;
        text_value(id, high - (high - low) * i / 2, raw_unit, text, sizeof(text));
        gfx_text(left - 6, gy + 5, &FONT_15, INK_BLACK, ALIGN_RIGHT, text);
        if (i < 2) gfx_dotted(left, gy, width, false, INK_BLACK);
    }
    // Time labels on the local clock's 0, 6, 12 and 18 o'clock.
    const int64_t start = s->chart_end - 86400;
    const int64_t local = start + s->utc_offset_s;
    for (int64_t tick = (local / 21600 + 1) * 21600; tick <= local + 86400; tick += 21600) {
        int tx = left + (int)((tick - local) * width / 86400);
        gfx_dotted(tx, top, height, true, INK_BLACK);
        text_time(tick, 0, text, sizeof(text));
        int half = gfx_text_width(&FONT_15, text) / 2;
        gfx_text(tx + half > x + w ? x + w - half : tx < left + half ? left + half : tx, top + height + 17, &FONT_15,
                 INK_BLACK, ALIGN_CENTER, text);
    }

    int previous = -1, px = 0, py = 0;
    for (int i = 0; i < SNAPSHOT_SERIES_POINTS; i++) {
        if (!snapshot_series_value(series, i, &v)) continue;
        int cx = left + i * (width - 2) / (SNAPSHOT_SERIES_POINTS - 1);
        int cy = top + height - (int)lround((v - low) / (high - low) * height);
        if (previous >= 0 && i - previous <= MAX_BRIDGE) {
            if (from_zero) {
                for (int fx = px; fx <= cx; fx++) {
                    int fy = py + (cy - py) * (fx - px) / (cx > px ? cx - px : 1);
                    for (int row = fy; row < top + height; row++) {
                        if (((fx + row) & 1) == 0) gfx_pixel(fx, row, ink);
                    }
                }
            }
            gfx_line(px, py, cx, cy, 2, ink);
        } else {
            gfx_rect(cx, cy - 1, 2, 2, ink);
        }
        previous = i;
        px = cx;
        py = cy;
    }
    gfx_rect(left, top + height, width, 1, INK_BLACK);
}

// How each chart is drawn, indexed by chart_kind_t.
static const struct {
    ink_t ink;       // line colour
    bool from_zero;  // start the axis at 0 and fill under the line
    double min_span; // least height of the axis, raw units
} STYLES[CHART_KINDS] = {
    [CHART_TEMPERATURE] = {INK_RED, false, 2}, [CHART_HUMIDITY] = {INK_BLUE, false, 10},
    [CHART_PRESSURE] = {INK_BLACK, false, 400}, [CHART_RAIN] = {INK_BLUE, true, 2},
    [CHART_WIND] = {INK_GREEN, true, 2},        [CHART_GUST] = {INK_GREEN, true, 2},
    [CHART_LIGHT] = {INK_BLACK, true, 1000},    [CHART_UV] = {INK_RED, true, 1},
};

// Draws the wind direction arrows under the wind chart.
// x, w: the chart's left edge and width. bottom: lowest y to use.
// s, convention: the data and which way arrows point. Returns: nothing (void).
static void arrow_strip(int x, int w, int bottom, const snapshot_t *s, wind_arrow_convention_t convention)
{
    for (int i = 0; i < s->arrow_count; i++) {
        const snapshot_arrow_t *a = &s->arrows[i];
        int cx = x + AXIS_WIDTH + (2 * a->slot + 1) * (w - AXIS_WIDTH) / (2 * SNAPSHOT_ARROWS);
        arrow(cx, bottom - ARROW_STRIP / 2, wind_arrows_rotation(convention, a->degrees), INK_BLACK);
    }
}

// See pages.h.
void page_charts_draw(int top, const snapshot_t *s, const page_context_t *c)
{
    // One chart fills the page and two share it as rows. Three or four make a
    // two-by-two grid, where a third chart gets the lower row to itself.
    const int count = s->charts.count, rows = count > 1 ? 2 : 1, half = GFX_WIDTH / 2 - 24, full = GFX_WIDTH - 24;
    const int h = (GFX_HEIGHT - top) / rows - (rows > 1 ? 8 : 12);
    for (int i = 0; i < count; i++) {
        const int row = count == 2 ? i : i / 2;
        const bool wide = count <= 2 || (count == 3 && i == 2);
        const int x = !wide && i % 2 == 1 ? GFX_WIDTH / 2 + 12 : 12, y = row == 0 ? top + 4 : top + h + 12;
        const int w = wide ? full : half, kind = s->charts.kind[i];
        const int strip = kind == CHART_WIND && s->arrow_count > 0 ? ARROW_STRIP : 0;
        chart(x, y, w, h - strip, CHARTS[kind].title, CHARTS[kind].id, CHARTS[kind].unit, &s->series[i], STYLES[kind].ink,
              STYLES[kind].from_zero, STYLES[kind].min_span, s);
        if (strip > 0) arrow_strip(x, w, y + h, s, c->wind_arrows);
    }
}
