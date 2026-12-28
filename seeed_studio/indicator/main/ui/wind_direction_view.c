// seeed_studio/indicator/main/ui/wind_direction_view.c
// Purpose:
//   Implementation of ui/wind_direction_view.h: custom-drawn (LVGL draw events, no canvas
//   buffers) arrow strip and compass for the Wind Direction chart.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "wind_direction_view.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../format/i18n.h"
#include "../format/local_time.h"
#include "../format/unit_preferences.h"
#include "../format/wind_arrows.h"
#include "../format/wind_rose.h"
#include "../fonts/sensecap_fonts.h"
#include "../storage/wind_arrow_store.h"

// How much history the strip covers, seconds. Fixed at 24 hours.
#define WINDOW_S 86400
// How many time buckets (so at most that many arrows) the window is cut into. Range
// [1, WIND_ARROWS_MAX]; 20 arrows leave each about 20 px on this 480 px-wide screen.
#define ARROW_BUCKETS 20
// Height of the strip, pixels. Fixed.
#define STRIP_HEIGHT 84
// Diameter of the compass dial, pixels, letters included. Fixed.
#define COMPASS_SIZE 190
// Radius of the dial's ring, pixels (leaves room for the N/E/S/W letters outside it).
#define COMPASS_RING_RADIUS 66
// Length of a strip arrow from tail to tip, pixels.
#define STRIP_ARROW_LENGTH 26
// The arrows' colours by speed band (calm, light, moderate, strong), 0xRRGGBB — teal, blue,
// orange, red, matching the other platforms.
static const uint32_t BAND_COLORS[WIND_ARROWS_BAND_COUNT] = {0x1FA79A, 0x3A7BD5, 0xF0922B, 0xD64545};
// Colour of an arrow with no speed reading, 0xRRGGBB (grey).
#define UNKNOWN_SPEED_COLOR 0x8A8F98
// Divisor of the strip's window giving how far back the compass's rim trail reaches: 4, i.e. a
// quarter. Must be > 0.
#define TRAIL_SPAN_FRACTION 4

// Everything the view shows; one view exists at a time (the chart screen), so file statics.
static const sensecap_history_point_t *s_directions = NULL; // the readings (not owned)
static size_t s_direction_count = 0; // entries in s_directions
static wind_arrow_t s_arrows[WIND_ARROWS_MAX]; // the strip's arrows, time order
static size_t s_arrow_count = 0; // valid entries in s_arrows, [0, WIND_ARROWS_MAX]
static time_t s_start = 0, s_end = 1;          // the strip's window
static int s_selected = -1;                    // the arrow the compass shows, or -1 for none
static wind_arrow_convention_t s_convention = WIND_ARROWS_FROM;
static lv_obj_t *s_strip = NULL, *s_compass = NULL, *s_readout = NULL; // widgets, NULL when no view exists

// The colour for a speed.
// has_speed: whether a speed is known. mps: wind speed in m/s, any value.
// Returns: the arrow colour.
static lv_color_t speed_color(bool has_speed, double mps)
{
    return lv_color_hex(has_speed ? BAND_COLORS[wind_arrows_speed_band(mps)] : UNKNOWN_SPEED_COLOR);
}

// Draws one arrow (a shaft with a two-stroke head), pointing along a bearing.
// ctx: the draw context from the draw event. cx, cy: the arrow's centre, screen pixels.
// rotation: clockwise degrees from straight up. length: tail-to-tip pixels. width: stroke width.
// color: stroke colour. opa: stroke opacity.
// Returns: nothing (void).
static void draw_arrow(lv_draw_ctx_t *ctx, double cx, double cy, double rotation, double length, int width,
                       lv_color_t color, lv_opa_t opa)
{
    double rad = rotation * M_PI / 180.0;
    double ux = sin(rad), uy = -cos(rad); // unit vector toward the tip (screen y grows downward)
    lv_point_t tail = {(lv_coord_t)lround(cx - ux * length / 2), (lv_coord_t)lround(cy - uy * length / 2)};
    lv_point_t tip = {(lv_coord_t)lround(cx + ux * length / 2), (lv_coord_t)lround(cy + uy * length / 2)};
    double head = length * 0.38;
    double left = rad + M_PI - 0.5, right = rad + M_PI + 0.5; // the head's two strokes sweep back from the tip
    lv_point_t a = {(lv_coord_t)lround(tip.x + sin(left) * head), (lv_coord_t)lround(tip.y - cos(left) * head)};
    lv_point_t b = {(lv_coord_t)lround(tip.x + sin(right) * head), (lv_coord_t)lround(tip.y - cos(right) * head)};
    lv_draw_line_dsc_t dsc;
    lv_draw_line_dsc_init(&dsc);
    dsc.color = color;
    dsc.opa = opa;
    dsc.width = width;
    dsc.round_start = dsc.round_end = 1;
    lv_draw_line(ctx, &dsc, &tail, &tip);
    lv_draw_line(ctx, &dsc, &tip, &a);
    lv_draw_line(ctx, &dsc, &tip, &b);
}

// The screen x of a moment on the strip.
// area: the strip's area. time: seconds since the epoch. Returns: pixels.
static double strip_x(const lv_area_t *area, time_t time)
{
    double fraction = (double)(time - s_start) / (double)(s_end - s_start);
    if (fraction < 0) fraction = 0;
    if (fraction > 1) fraction = 1;
    const double margin = STRIP_ARROW_LENGTH / 2.0 + 2;
    return area->x1 + margin + fraction * (lv_area_get_width(area) - 2 * margin);
}

// LV_EVENT_DRAW_MAIN handler for the strip: a baseline, then each arrow, the selected one on
// a highlight. e: the draw event. Returns: nothing (void).
static void strip_draw_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_area_t area;
    lv_obj_get_coords(obj, &area);
    lv_color_t ink = lv_obj_get_style_text_color(obj, LV_PART_MAIN);
    double cy = (area.y1 + area.y2) / 2.0;

    lv_draw_line_dsc_t base;
    lv_draw_line_dsc_init(&base);
    base.color = ink;
    base.opa = LV_OPA_20;
    base.width = 1;
    lv_point_t p1 = {area.x1, (lv_coord_t)cy}, p2 = {area.x2, (lv_coord_t)cy};
    lv_draw_line(ctx, &base, &p1, &p2);

    for (size_t i = 0; i < s_arrow_count; i++) {
        double x = strip_x(&area, s_arrows[i].time);
        if ((int)i == s_selected) {
            lv_draw_rect_dsc_t hi;
            lv_draw_rect_dsc_init(&hi);
            hi.bg_color = ink;
            hi.bg_opa = LV_OPA_20;
            hi.radius = 6;
            lv_area_t box = {(lv_coord_t)(x - 12), area.y1 + 2, (lv_coord_t)(x + 12), area.y2 - 2};
            lv_draw_rect(ctx, &hi, &box);
        }
        // Longer arrows mean stronger wind, so speed doesn't rely on colour alone.
        draw_arrow(ctx, x, cy, wind_arrows_rotation(s_convention, s_arrows[i].degrees),
                   STRIP_ARROW_LENGTH * wind_arrows_needle_scale(s_arrows[i].has_speed, s_arrows[i].speed_mps), 3,
                   speed_color(s_arrows[i].has_speed, s_arrows[i].speed_mps), LV_OPA_COVER);
    }
}

// LV_EVENT_DRAW_MAIN handler for the compass: the ring, then (for the selected arrow) the rim
// trail of earlier readings and the needle. e: the draw event. Returns: nothing (void).
static void compass_draw_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_area_t area;
    lv_obj_get_coords(obj, &area);
    lv_color_t ink = lv_obj_get_style_text_color(obj, LV_PART_MAIN);
    lv_point_t centre = {(area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2};

    lv_draw_arc_dsc_t ring;
    lv_draw_arc_dsc_init(&ring);
    ring.color = ink;
    ring.opa = LV_OPA_40;
    ring.width = 2;
    lv_draw_arc(ctx, &ring, &centre, COMPASS_RING_RADIUS, 0, 360);

    if (s_selected < 0 || (size_t)s_selected >= s_arrow_count) {
        return;
    }
    const wind_arrow_t *arrow = &s_arrows[s_selected];

    // Rim trail: up to 10 earlier readings across the quarter of the window before this arrow,
    // fainter the older they are.
    double trail[WIND_ARROWS_TRAIL_MAX];
    size_t trail_count = wind_arrows_trail(s_directions, s_direction_count, arrow->time,
                                           (time_t)(WINDOW_S / TRAIL_SPAN_FRACTION), trail, WIND_ARROWS_TRAIL_MAX);
    for (size_t k = 0; k < trail_count; k++) {
        double rad = wind_arrows_rotation(s_convention, trail[k]) * M_PI / 180.0;
        lv_draw_rect_dsc_t dot;
        lv_draw_rect_dsc_init(&dot);
        dot.bg_color = ink;
        dot.bg_opa = (lv_opa_t)(40 + (160 * (k + 1)) / (trail_count + 1));
        dot.radius = LV_RADIUS_CIRCLE;
        lv_coord_t dx = (lv_coord_t)lround(sin(rad) * (COMPASS_RING_RADIUS - 8));
        lv_coord_t dy = (lv_coord_t)lround(-cos(rad) * (COMPASS_RING_RADIUS - 8));
        lv_area_t box = {centre.x + dx - 3, centre.y + dy - 3, centre.x + dx + 3, centre.y + dy + 3};
        lv_draw_rect(ctx, &dot, &box);
    }

    // Needle: an arrow through the centre, in the speed colour, longer the stronger the wind.
    draw_arrow(ctx, centre.x, centre.y, wind_arrows_rotation(s_convention, arrow->degrees),
               COMPASS_RING_RADIUS * 1.5 * wind_arrows_needle_scale(arrow->has_speed, arrow->speed_mps), 5, speed_color(arrow->has_speed, arrow->speed_mps), LV_OPA_COVER);
}

// The readout under/next to the compass for the selected arrow: e.g. "NNW 332°", the speed in
// the display unit, and the local time. Takes no arguments. Returns: nothing (void).
static void update_readout(void)
{
    if (s_readout == NULL) return;
    if (s_selected < 0 || (size_t)s_selected >= s_arrow_count) {
        lv_label_set_text(s_readout, "");
        return;
    }
    const wind_arrow_t *arrow = &s_arrows[s_selected];
    int sector = (int)((arrow->degrees + 11.25) / 22.5) % WIND_ROSE_SECTORS;
    time_t local = arrow->time + local_time_utc_offset_seconds();
    struct tm tm;
    gmtime_r(&local, &tm);
    char speed[24] = "";
    if (arrow->has_speed) {
        double value;
        const char *unit;
        unit_preferences_apply("4105", arrow->speed_mps, "m/s", &value, &unit);
        snprintf(speed, sizeof(speed), "\n%.1f %s", value, unit);
    }
    lv_label_set_text_fmt(s_readout, "%s %d\xC2\xB0%s\n%02d:%02d", tr(WIND_ROSE_SECTOR_NAMES[sector]),
                          (int)lround(arrow->degrees), speed, tm.tm_hour, tm.tm_min);
}

// LV_EVENT_PRESSING handler for the strip: selects the arrow nearest the touch and redraws.
// e: the event. Returns: nothing (void).
static void strip_touch_cb(lv_event_t *e)
{
    lv_indev_t *indev = lv_indev_get_act();
    if (indev == NULL || s_arrow_count == 0) return;
    lv_point_t point;
    lv_indev_get_point(indev, &point);
    lv_area_t area;
    lv_obj_get_coords(s_strip, &area);
    int best = 0;
    double best_gap = 1e9;
    for (size_t i = 0; i < s_arrow_count; i++) {
        double gap = fabs(strip_x(&area, s_arrows[i].time) - point.x);
        if (gap < best_gap) {
            best_gap = gap;
            best = (int)i;
        }
    }
    if (best != s_selected) {
        s_selected = best;
        lv_obj_invalidate(s_strip);
        lv_obj_invalidate(s_compass);
        update_readout();
    }
    (void)e;
}

// Creates a transparent, borderless, padding-free container.
// parent: its parent. Returns: the container.
static lv_obj_t *plain_box(lv_obj_t *parent)
{
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    return box;
}

// Adds one letter (N/E/S/W) around the compass.
// dial: the compass object. letter: the untranslated letter. bearing: where it sits, degrees.
// Returns: nothing (void).
static void add_compass_letter(lv_obj_t *dial, const char *letter, double bearing)
{
    lv_obj_t *label = lv_label_create(dial);
    lv_label_set_text(label, tr(letter));
    lv_obj_set_style_text_font(label, &sensecap_latin_14, 0);
    double rad = bearing * M_PI / 180.0;
    double r = COMPASS_RING_RADIUS + 14;
    lv_obj_align(label, LV_ALIGN_CENTER, (lv_coord_t)lround(sin(rad) * r), (lv_coord_t)lround(-cos(rad) * r));
}

// See wind_direction_view.h.
void wind_direction_view_create(lv_obj_t *parent, const sensecap_history_point_t *directions, size_t direction_count,
                                const sensecap_history_point_t *speeds, size_t speed_count)
{
    s_directions = directions;
    s_direction_count = direction_count;
    s_convention = wind_arrow_store_get();
    s_end = direction_count > 0 ? directions[direction_count - 1].time : local_time_now();
    s_start = s_end - WINDOW_S;
    s_arrow_count = wind_arrows_build(directions, direction_count, speeds, speed_count, s_start, s_end,
                                      ARROW_BUCKETS, s_arrows, WIND_ARROWS_MAX);
    s_selected = s_arrow_count > 0 ? (int)s_arrow_count - 1 : -1;

    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(parent, 10, 0);

    // The strip: touch (or drag along) it to move the compass to an earlier time.
    s_strip = plain_box(parent);
    lv_obj_set_size(s_strip, lv_pct(100), STRIP_HEIGHT);
    lv_obj_add_flag(s_strip, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_strip, strip_draw_cb, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_event_cb(s_strip, strip_touch_cb, LV_EVENT_PRESSING, NULL);

    // Below it: the compass on the left, the readout and speed legend on the right.
    lv_obj_t *row = plain_box(parent);
    lv_obj_set_size(row, lv_pct(100), COMPASS_SIZE);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    s_compass = plain_box(row);
    lv_obj_set_size(s_compass, COMPASS_SIZE, COMPASS_SIZE);
    lv_obj_add_event_cb(s_compass, compass_draw_cb, LV_EVENT_DRAW_MAIN, NULL);
    add_compass_letter(s_compass, "N", 0);
    add_compass_letter(s_compass, "E", 90);
    add_compass_letter(s_compass, "S", 180);
    add_compass_letter(s_compass, "W", 270);

    lv_obj_t *side = plain_box(row);
    lv_obj_set_size(side, 200, COMPASS_SIZE);
    lv_obj_set_flex_flow(side, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(side, 12, 0);
    lv_obj_set_flex_align(side, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    s_readout = lv_label_create(side);
    lv_obj_set_style_text_font(s_readout, &sensecap_latin_24, 0);
    update_readout();

    // Legend: each band's range in the user's speed unit, in its own colour.
    lv_obj_t *legend = lv_label_create(side);
    lv_label_set_recolor(legend, true);
    lv_obj_set_style_text_font(legend, &sensecap_latin_14, 0);
    char text[200] = "";
    size_t n = 0;
    for (int band = 0; band < WIND_ARROWS_BAND_COUNT; band++) {
        double lo, hi = 0;
        const char *unit;
        unit_preferences_apply("4105", band == 0 ? 0 : WIND_ARROWS_BAND_EDGES_MPS[band - 1], "m/s", &lo, &unit);
        char range[40];
        if (band < WIND_ARROWS_BAND_COUNT - 1) {
            unit_preferences_apply("4105", WIND_ARROWS_BAND_EDGES_MPS[band], "m/s", &hi, &unit);
            snprintf(range, sizeof(range), "%.0f-%.0f %s", lo, hi, unit);
        } else {
            snprintf(range, sizeof(range), "%.0f+ %s", lo, unit);
        }
        // The colour is on the range text itself: the small-square glyph isn't in this firmware's fonts.
        n += (size_t)snprintf(text + n, sizeof(text) - n, "%s#%06X %s#", band ? "\n" : "", (unsigned)BAND_COLORS[band],
                              range);
    }
    lv_label_set_text(legend, text);
}
