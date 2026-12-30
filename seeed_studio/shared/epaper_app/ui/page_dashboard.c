// seeed_studio/shared/epaper_app/ui/page_dashboard.c
// Purpose:
//   The Dashboard page: banners, the large temperature and the grid of readings.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "format/feels_like.h"
#include "format/i18n.h"
#include "format/measurement.h"
#include "format/station_health.h"
#include "format/trend.h"
#include "format/wind_rose.h"
#include "model/schedule.h"
#include "ui/gfx.h"
#include "ui/pages.h"
#include "ui/text_format.h"

// Height of one banner, pixels.
#define BANNER_HEIGHT 28
// Most banners shown, so the grid keeps enough room.
#define BANNERS_MAX 3
// Width of the large temperature's column, pixels.
#define HERO_WIDTH 316
// Columns in the grid of readings.
#define COLUMNS 3
// Height of the credit line at the bottom, pixels.
#define FOOTER_HEIGHT 22
// Raw temperature unit.
#define CELSIUS "\xC2\xB0" "C"

// Draws one banner across the page.
// top: its y. fill: background ink. text: translated. colour: whether the panel
// has more than black and white. Returns: nothing (void).
static void banner(int top, ink_t fill, const char *text, bool colour)
{
    gfx_rect(0, top, GFX_WIDTH, BANNER_HEIGHT - 2, fill);
    if (fill == INK_YELLOW && !colour) { // prints white, so give it an edge
        gfx_rect(0, top, GFX_WIDTH, 2, INK_BLACK);
        gfx_rect(0, top + BANNER_HEIGHT - 4, GFX_WIDTH, 2, INK_BLACK);
        gfx_rect(0, top, 4, BANNER_HEIGHT - 2, INK_BLACK);
        gfx_rect(GFX_WIDTH - 4, top, 4, BANNER_HEIGHT - 2, INK_BLACK);
    }
    gfx_text_fit(12, top + 19, GFX_WIDTH - 24, &FONT_18, fill == INK_YELLOW ? INK_BLACK : INK_WHITE, ALIGN_LEFT, text);
}

// Draws the banners, most important first: lost connection, alerts, station warnings.
// top: first free y. Returns: the y below them.
static int banners(int top, const snapshot_t *s, const page_context_t *c)
{
    int used = 0;
    char text[160], when[40];
    if (s->failures >= SCHEDULE_FAILURES_BEFORE_NOTICE) {
        text_when(s->updated, c->now, s->utc_offset_s, when, sizeof(when));
        snprintf(text, sizeof(text), tr("No connection since %s"), when);
        banner(top + used++ * BANNER_HEIGHT, INK_BLACK, text, c->profile->colour);
    }
    char health[192];
    size_t warnings = station_health_format(health, sizeof(health), (time_t)s->reading_time, s->has_status ? &s->status : NULL,
                                            c->now, s->utc_offset_s, NULL);
    // Without a connection the readings are bound to be old; don't say it twice.
    if (used > 0) warnings = 0;
    // Leave the station at least one line when there are several alerts.
    int room = BANNERS_MAX - used - (warnings > 0 ? 1 : 0);
    int shown = s->alerts.shown < room ? s->alerts.shown : room;
    for (int i = 0; i < shown; i++) {
        const nws_alert_t *alert = &s->alerts.items[i];
        int n = snprintf(text, sizeof(text), "%s", alert->event);
        if (alert->ends > 0) {
            char until[64];
            text_when(alert->ends, c->now, s->utc_offset_s, when, sizeof(when));
            snprintf(until, sizeof(until), tr("Until %s"), when);
            n += snprintf(text + n, sizeof(text) - (size_t)n, " \xC2\xB7 %s", until);
        }
        if (i == shown - 1 && s->alerts.total > shown) {
            snprintf(text + n, sizeof(text) - (size_t)n, "  (+%d)", s->alerts.total - shown);
        }
        banner(top + used++ * BANNER_HEIGHT, alert->severity <= NWS_SEVERITY_SEVERE ? INK_RED : INK_YELLOW, text,
               c->profile->colour);
    }
    char *line = health;
    for (size_t i = 0; i < warnings && used < BANNERS_MAX; i++) {
        char *end = strchr(line, '\n');
        if (end != NULL) *end = '\0';
        banner(top + used++ * BANNER_HEIGHT, INK_BLACK, line, c->profile->colour);
        if (end == NULL) break;
        line = end + 1;
    }
    return top + used * BANNER_HEIGHT;
}

// Draws the large temperature with feels-like, 24-hour range and trend.
// top, bottom: the space it's centred in. Returns: nothing (void).
static void hero(int top, int bottom, const snapshot_t *s)
{
    const int center = HERO_WIDTH / 2;
    const snapshot_tile_t *t = snapshot_tile(s, "4097");
    int y = (top + bottom) / 2 - 10;
    if (t == NULL) {
        gfx_text(center, y, &FONT_36, INK_BLACK, ALIGN_CENTER, "\xE2\x80\x94");
        gfx_text(center, y + 40, &FONT_18, INK_BLACK, ALIGN_CENTER, tr("Temperature"));
        return;
    }
    char number[24], text[80];
    const char *unit = text_value("4097", (double)t->value, CELSIUS, number, sizeof(number));
    const int unit_width = gfx_text_width(&FONT_36, unit) + 4;
    // Three digits and a decimal don't fit; drop the decimal, unless an absurd
    // reading has so many digits that it was cut off already.
    char *point = strchr(number, '.');
    if (point != NULL && gfx_text_width(&FONT_104, number) + unit_width > HERO_WIDTH - 8) *point = '\0';
    const int width = gfx_text_width(&FONT_104, number);
    const int x = center - (width + unit_width) / 2;
    gfx_text(x, y, &FONT_104, INK_BLACK, ALIGN_LEFT, number);
    gfx_text(x + width + 4, y - FONT_104.cap_height + FONT_36.cap_height, &FONT_36, INK_BLACK, ALIGN_LEFT, unit);

    y += 42;
    const snapshot_tile_t *humidity = snapshot_tile(s, "4098"), *wind = snapshot_tile(s, "4105");
    double feels;
    if (feels_like_c((double)t->value, humidity != NULL, humidity ? (double)humidity->value : 0, wind != NULL,
                     wind ? (double)wind->value : 0, &feels)) {
        text_value_unit("4097", feels, CELSIUS, number, sizeof(number));
        snprintf(text, sizeof(text), tr("Feels like %s"), number);
        gfx_text_fit(center, y, HERO_WIDTH - 16, &FONT_24, INK_BLACK, ALIGN_CENTER, text);
        y += 32;
    }
    if (t->flags & SNAPSHOT_TILE_HAS_RANGE) {
        char low[24], high[24];
        text_value("4097", (double)t->low, CELSIUS, low, sizeof(low));
        text_value("4097", (double)t->high, CELSIUS, high, sizeof(high));
        snprintf(text, sizeof(text), "%s %s\xC2\xB0   %s %s\xC2\xB0", tr("Min"), low, tr("Max"), high);
        gfx_text_fit(center, y, HERO_WIDTH - 16, &FONT_18, INK_BLACK, ALIGN_CENTER, text);
        y += 26;
    }
    if (t->flags & SNAPSHOT_TILE_HAS_TREND) {
        trend_format(text, sizeof(text), "4097", (double)t->trend_from, (double)t->trend_to, CELSIUS);
        gfx_text_fit(center, y, HERO_WIDTH - 16, &FONT_18, INK_BLACK, ALIGN_CENTER, text);
    }
}

// The English title of a tile. id: tile ID. Returns: a static or thread-local string.
static const char *title(const char *id)
{
    if (strcmp(id, "air_quality") == 0) return "Air Quality";
    if (strcmp(id, "indoor_temp") == 0) return "Indoor Temperature";
    if (strcmp(id, "indoor_humidity") == 0) return "Indoor Humidity";
    return measurement_info_for(id)->label;
}

// Draws one reading in its grid cell. x, y, w, h: the cell. Returns: nothing (void).
static void tile(int x, int y, int w, int h, const snapshot_tile_t *t)
{
    char number[24], text[64];
    const int inner = w - 16;
    x += 8;
    int lines = gfx_text_wrap(x, y + 16, inner, h >= 80 ? 2 : 1, &FONT_15, INK_BLACK, ALIGN_LEFT, tr(title(t->id)));
    int base = y + 16 + (lines - 1) * FONT_15.line_height + 26;
    const char *unit = text_value(t->id, (double)t->value, t->unit, number, sizeof(number));
    gfx_text(x, base, &FONT_24, INK_BLACK, ALIGN_LEFT, number);
    const int gap = strcmp(unit, "%") == 0 || strcmp(unit, "\xC2\xB0") == 0 ? 2 : 5;
    const int used = gfx_text_width(&FONT_24, number) + gap;
    gfx_text_fit(x + used, base, inner - used, &FONT_15, INK_BLACK, ALIGN_LEFT, unit);
    text[0] = '\0';
    if (strcmp(t->id, "4104") == 0) {
        int sector = (int)floor(fmod((double)t->value, 360) / 22.5 + 0.5) & 15;
        snprintf(text, sizeof(text), "%s", tr(WIND_ROSE_SECTOR_NAMES[sector]));
    } else if (t->flags & SNAPSHOT_TILE_HAS_TREND) {
        trend_format(text, sizeof(text), t->id, (double)t->trend_from, (double)t->trend_to, t->unit);
    } else if (t->flags & SNAPSHOT_TILE_HAS_RANGE) {
        char low[24], high[24];
        text_value(t->id, (double)t->low, t->unit, low, sizeof(low));
        text_value(t->id, (double)t->high, t->unit, high, sizeof(high));
        snprintf(text, sizeof(text), "%s \xE2\x80\x93 %s", low, high);
    }
    gfx_text_fit(x, base + 19, inner, &FONT_15, INK_BLACK, ALIGN_LEFT, text);
}

// See pages.h. The large figure is always the temperature, even if the user
// hid that tile, so it isn't repeated in the grid.
void page_dashboard_draw(int top, const snapshot_t *s, const page_context_t *c)
{
    top = banners(top, s, c);
    const int bottom = GFX_HEIGHT - FOOTER_HEIGHT;
    hero(top, bottom, s);
    gfx_rect(HERO_WIDTH, top, 1, bottom - top, INK_BLACK);

    int count = 0;
    for (int i = 0; i < s->tile_count; i++) count += strcmp(s->tiles[i].id, "4097") != 0;
    int rows = (count + COLUMNS - 1) / COLUMNS;
    if (rows > 4) rows = 4;
    const int width = (GFX_WIDTH - HERO_WIDTH) / COLUMNS, height = rows ? (bottom - top) / rows : 0;
    for (int i = 0, cell = 0; i < s->tile_count && cell < rows * COLUMNS; i++) {
        if (strcmp(s->tiles[i].id, "4097") == 0) continue;
        int x = HERO_WIDTH + cell % COLUMNS * width, y = top + cell / COLUMNS * height;
        // Centre the text block in tall cells.
        int pad = height > 96 ? (height - 96) / 2 : 0;
        tile(x, y + pad, width, height, &s->tiles[i]);
        if (cell % COLUMNS > 0) gfx_dotted(x, y + 4, height - 8, true, INK_BLACK);
        if (cell % COLUMNS == 0 && cell > 0) gfx_dotted(x + 8, y, GFX_WIDTH - x - 16, false, INK_BLACK);
        cell++;
    }

    char credit[160] = "";
    if (snapshot_tile(s, "air_quality") != NULL) {
        snprintf(credit, sizeof(credit), "%s: Open-Meteo.com (CC BY 4.0)", tr("Air Quality"));
    }
    if (s->alerts.shown > 0) {
        size_t n = strlen(credit);
        snprintf(credit + n, sizeof(credit) - n, "%s%s: National Weather Service", n ? "  \xC2\xB7  " : "", tr("Weather Alerts"));
    }
    gfx_rect(0, bottom, GFX_WIDTH, 1, INK_BLACK);
    gfx_text_fit(12, GFX_HEIGHT - 6, GFX_WIDTH - 24, &FONT_15, INK_BLACK, ALIGN_LEFT, credit);
}
