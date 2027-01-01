// seeed_studio/shared/epaper_app/ui/small_pages.c
// Purpose:
//   Implementation of ui/small_pages.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "ui/small_pages.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "format/day_records.h"
#include "format/feels_like.h"
#include "format/i18n.h"
#include "format/measurement.h"
#include "format/wind_rose.h"
#include "model/tiles.h"
#include "ui/banners.h"
#include "ui/gfx.h"
#include "ui/qr.h"
#include "ui/text_format.h"
#include "ui/weather_icon.h"

// Space left at the screen's edges and around columns, pixels.
#define MARGIN 4
// Distance between lines of small text, pixels, and on the About page, which has more of them.
#define LINE 18
#define ABOUT_LINE 16
// Heights of the notice at the top, its rule included, and of the line at the bottom, pixels.
#define BANNER_HEIGHT 18
#define FOOTER_HEIGHT 17
// Width of the large temperature's column, pixels.
#define HERO_WIDTH 140
// Height of the large temperature with the two lines under it, pixels.
#define HERO_HEIGHT 84
// Readings beside the temperature.
#define DASHBOARD_ROWS 3
// Columns and rows of the page with the other readings.
#define READINGS_COLUMNS 2
#define READINGS_ROWS 4
// Days on the Forecast page.
#define DAYS 5
// Longest side of a QR code, pixels: 29 modules of 3, or 25.
#define SETUP_QR_BOX 87
#define ABOUT_QR_BOX 75
// Raw temperature unit.
#define CELSIUS "\xC2\xB0" "C"

// Draws the rule and credit at the bottom. left: text at the left, or "".
// credit: whose data this is, or ""; each is shortened to fit. Returns: nothing (void).
static void footer(const char *left, const char *credit)
{
    const int bottom = gfx_height(), width = gfx_width() - 2 * MARGIN;
    const int used = left[0] != '\0' ? gfx_text_width(&FONT_15, left) + 3 * MARGIN : 0;
    gfx_rect(0, bottom - FOOTER_HEIGHT, gfx_width(), 1, INK_BLACK);
    gfx_text_fit(MARGIN, bottom - 4, width, &FONT_15, INK_BLACK, ALIGN_LEFT, left);
    if (credit[0] != '\0') gfx_text_fit(MARGIN + width, bottom - 4, width - used, &FONT_15, INK_BLACK, ALIGN_RIGHT, credit);
}

// The English title of a tile. id: tile ID. Returns: a static or thread-local string.
static const char *title(const char *id)
{
    if (strcmp(id, TILE_ID_AIR_QUALITY) == 0) return "Air Quality";
    if (strcmp(id, TILE_ID_INDOOR_TEMP) == 0) return "Indoor Temperature";
    if (strcmp(id, TILE_ID_INDOOR_HUMIDITY) == 0) return "Indoor Humidity";
    return measurement_info_for(id)->label;
}

// Draws one reading: its name, then its value. x, y, w: the cell, 31 pixels high
// at least. t: the reading. Returns: nothing (void).
static void reading(int x, int y, int w, const snapshot_tile_t *t)
{
    char text[64];
    const char *note = "";
    gfx_text_fit(x, y + 13, w, &FONT_15, INK_BLACK, ALIGN_LEFT, tr(title(t->id)));
    text_value_unit(t->id, (double)t->value, t->unit, text, sizeof(text));
    if (strcmp(t->id, "4104") == 0) { // a bearing means more as a compass point too
        note = tr(WIND_ROSE_SECTOR_NAMES[(int)floor(fmod((double)t->value, 360) / 22.5 + 0.5) & 15]);
    } else if (strcmp(t->id, TILE_ID_AIR_QUALITY) == 0) { // its licence asks for credit wherever it's shown
        note = "Open-Meteo";
    }
    gfx_text_fit(x, y + 30, w, &FONT_18, INK_BLACK, ALIGN_LEFT, text);
    if (note[0] == '\0') return;
    const int used = gfx_text_width(&FONT_18, text) + 2 * MARGIN;
    gfx_text_fit(x + used, y + 30, w - used, &FONT_15, INK_BLACK, ALIGN_LEFT, note);
}

// Draws some of the readings, in the user's order, leaving out the temperature.
// x, top, w, bottom: where. columns, rows: of the grid. skip: readings to pass
// over first. s: the data. Returns: nothing (void).
static void readings(int x, int top, int w, int bottom, int columns, int rows, int skip, const snapshot_t *s)
{
    for (int i = 0, n = 0; i < s->tile_count; i++) {
        if (strcmp(s->tiles[i].id, TILE_ID_TEMPERATURE) == 0) continue;
        const int cell = n++ - skip;
        if (cell < 0) continue;
        if (cell >= columns * rows) break;
        const int width = w / columns, height = (bottom - top) / rows;
        reading(x + cell % columns * width, top + cell / columns * height, width - 2 * MARGIN, &s->tiles[i]);
    }
}

// Draws the large temperature with feels-like and the 24-hour range.
// top, bottom: the space it's centred in. s: the data. Returns: nothing (void).
static void hero(int top, int bottom, const snapshot_t *s)
{
    const int center = HERO_WIDTH / 2, width = HERO_WIDTH - 2 * MARGIN;
    const snapshot_tile_t *t = snapshot_tile(s, TILE_ID_TEMPERATURE);
    int y = top + (bottom - top - HERO_HEIGHT) / 2 + FONT_56.cap_height + 2;
    if (t == NULL) {
        gfx_text(center, y, &FONT_36, INK_BLACK, ALIGN_CENTER, "\xE2\x80\x94");
        gfx_text_fit(center, y + LINE + 4, width, &FONT_15, INK_BLACK, ALIGN_CENTER, tr("Temperature"));
        return;
    }
    char number[24], text[80];
    const char *unit = text_value(t->id, (double)t->value, CELSIUS, number, sizeof(number));
    const int unit_width = gfx_text_width(&FONT_18, unit) + 2;
    char *point = strchr(number, '.');
    // Drop the decimal if it doesn't fit.
    if (point != NULL && gfx_text_width(&FONT_56, number) + unit_width > width) *point = '\0';
    const int number_width = gfx_text_width(&FONT_56, number), x = center - (number_width + unit_width) / 2;
    gfx_text(x, y, &FONT_56, INK_BLACK, ALIGN_LEFT, number);
    gfx_text(x + number_width + 2, y - FONT_56.cap_height + FONT_18.cap_height, &FONT_18, INK_BLACK, ALIGN_LEFT, unit);

    y += LINE + 4;
    const snapshot_tile_t *humidity = snapshot_tile(s, "4098"), *wind = snapshot_tile(s, "4105");
    double feels;
    if (feels_like_c((double)t->value, humidity != NULL, humidity ? (double)humidity->value : 0, wind != NULL,
                     wind ? (double)wind->value : 0, &feels)) {
        text_value(t->id, feels, CELSIUS, number, sizeof(number));
        strncat(number, "\xC2\xB0", sizeof(number) - strlen(number) - 1);
        snprintf(text, sizeof(text), tr("Feels like %s"), number);
        gfx_text_fit(center, y, width, &FONT_15, INK_BLACK, ALIGN_CENTER, text);
        y += LINE;
    }
    if (t->flags & SNAPSHOT_TILE_HAS_RANGE) {
        char low[24], high[24];
        text_value(t->id, (double)t->low, CELSIUS, low, sizeof(low));
        text_value(t->id, (double)t->high, CELSIUS, high, sizeof(high));
        snprintf(text, sizeof(text), "%s\xC2\xB0 \xE2\x80\x93 %s\xC2\xB0", low, high);
        gfx_text_fit(center, y, width, &FONT_15, INK_BLACK, ALIGN_CENTER, text);
    }
}

// Draws the Dashboard. s, c: as for pages_draw(). Returns: nothing (void).
static void dashboard(const snapshot_t *s, const page_context_t *c)
{
    const int bottom = gfx_height() - FOOTER_HEIGHT;
    int top = 0;
    static banner_t banner;
    if (banners_choose(s, c, 1, &banner) > 0) {
        gfx_rect(0, 0, gfx_width(), BANNER_HEIGHT - 1, banner.fill);
        gfx_text_fit(MARGIN, 13, gfx_width() - 2 * MARGIN, &FONT_15, banner_text_ink(banner.fill), ALIGN_LEFT, banner.text);
        top = BANNER_HEIGHT;
    }
    hero(top, bottom, s);
    gfx_rect(HERO_WIDTH, top, 1, bottom - top, INK_BLACK);
    const int x = HERO_WIDTH + 2 * MARGIN;
    readings(x, top, gfx_width() - x + MARGIN, bottom, 1, DASHBOARD_ROWS, 0, s);

    char when[40], text[64] = "";
    if (s->reading_time > 0) {
        text_when(s->reading_time, c->now, s->utc_offset_s, when, sizeof(when));
        snprintf(text, sizeof(text), tr("As of %s"), when);
    }
    footer(text, s->alerts.shown > 0 ? "weather.gov" : "");
}

// Draws the Forecast page. s, c: as for pages_draw(). Returns: nothing (void).
static void forecast(const snapshot_t *s, const page_context_t *c)
{
    const forecast_t *f = &s->forecast;
    if (f->source == FORECAST_SOURCE_NONE || f->day_count == 0) {
        gfx_text_wrap(gfx_width() / 2, gfx_height() / 2, gfx_width() - 2 * MARGIN, 2, &FONT_18, INK_BLACK, ALIGN_CENTER,
                      tr("No Forecast Available"));
        return;
    }
    const int32_t today = day_records_day_number(c->now, s->utc_offset_s);
    const int width = gfx_width() / DAYS;
    for (int i = 0; i < f->day_count && i < DAYS; i++) {
        const forecast_day_t *d = &f->days[i];
        const int x = i * width + width / 2;
        char text[24];
        // 1970-01-01 was a Thursday (4, counting from Sunday).
        const char *name = i18n_weekday((int)(((d->day + 4) % 7 + 7) % 7));
        if (d->day == today && gfx_text_width(&FONT_15, tr("Today")) <= width - 2) name = tr("Today");
        gfx_text_fit(x, 14, width - 2, &FONT_15, INK_BLACK, ALIGN_CENTER, name);
        weather_icon_draw(x, 44, (forecast_icon_t)d->icon);
        text_forecast_temp(d->high_f, text, sizeof(text));
        gfx_text(x, 87, &FONT_18, INK_BLACK, ALIGN_CENTER, text);
        text_forecast_temp(d->low_f, text, sizeof(text));
        gfx_text(x, 105, &FONT_15, INK_BLACK, ALIGN_CENTER, text);
        if (i > 0) gfx_dotted(i * width, 4, gfx_height() - FOOTER_HEIGHT - 8, true, INK_BLACK);
    }
    footer("", f->source == FORECAST_SOURCE_NWS ? "National Weather Service" : "Open-Meteo.com (CC BY 4.0)");
}

// Draws the About page: the version, where the settings are, and the credits.
// The licences are on the web page. c: as for pages_draw(). Returns: nothing (void).
static void about(const page_context_t *c)
{
    const bool web = c->address[0] != '\0';
    char version[48], address[32] = "", pin[32] = "";
    snprintf(version, sizeof(version), "SenseCAP Weather %s", c->version);
    if (web) {
        snprintf(address, sizeof(address), "http://%s", c->address);
        snprintf(pin, sizeof(pin), "PIN: %s", c->pin);
    }
    // The address of the source code takes two lines.
    const char *const lines[] = {
        version,
        "\xC2\xA9 2026 David Mercer",
        web ? address : tr("No Connection"),
        web && c->pin[0] == '\0' ? tr("PIN: the one you set") : pin,
        "Open-Meteo (CC BY 4.0)",
        "weather.gov",
        "github.com/dewmercer/",
        "SenseCAPWeather",
    };
    const int qr_left = gfx_width() - 2 * MARGIN - ABOUT_QR_BOX;
    for (int i = 0; i < (int)(sizeof(lines) / sizeof(lines[0])); i++) { // all clear of the QR code
        gfx_text_fit(MARGIN, 13 + i * ABOUT_LINE, qr_left - 3 * MARGIN, &FONT_15, i == 0 ? INK_RED : INK_BLACK, ALIGN_LEFT, lines[i]);
    }
    if (!web) return;
    // Over HTTP, as phones balk at the device's own certificate.
    strcat(address, "/");
    qr_draw(qr_left, 2 * MARGIN, ABOUT_QR_BOX, address);
}

// See small_pages.h.
void small_pages_draw(page_t page, const snapshot_t *s, const page_context_t *c)
{
    gfx_clear(INK_WHITE);
    switch (page) {
    case PAGE_STATION:
        readings(MARGIN, 1, gfx_width(), gfx_height(), READINGS_COLUMNS, READINGS_ROWS, DASHBOARD_ROWS, s);
        gfx_dotted(gfx_width() / READINGS_COLUMNS - MARGIN / 2, 4, gfx_height() - 8, true, INK_BLACK);
        break;
    case PAGE_FORECAST: forecast(s, c); break;
    case PAGE_ABOUT: about(c); break;
    default: dashboard(s, c); break;
    }
}

// See small_pages.h.
void small_pages_draw_notice(const char *heading, const char *text)
{
    const int width = gfx_width() - 2 * MARGIN;
    gfx_clear(INK_WHITE);
    gfx_text_fit(gfx_width() / 2, 20, width, &FONT_18, INK_BLACK, ALIGN_CENTER, heading);
    gfx_text_wrap(gfx_width() / 2, 44, width, 5, &FONT_15, INK_BLACK, ALIGN_CENTER, text);
}

// Draws one of the two steps. x, width: its column. number: "1" or "2".
// code: for the QR code. first, second: the lines under it. Returns: nothing (void).
static void step(int x, int width, const char *number, const char *code, const char *first, const char *second)
{
    const int side = qr_draw(x, MARGIN, SETUP_QR_BOX, code);
    gfx_text(x + side + 3 * MARGIN, MARGIN + FONT_36.cap_height, &FONT_36, INK_RED, ALIGN_LEFT, number);
    gfx_text_fit(x, 107, width, &FONT_15, INK_BLACK, ALIGN_LEFT, first);
    gfx_text_fit(x, 124, width, &FONT_15, INK_BLACK, ALIGN_LEFT, second);
}

// See small_pages.h.
void small_pages_draw_setup(const setup_context_t *c)
{
    char code[96], first[48], second[96];
    const int half = gfx_width() / 2, width = half - 2 * MARGIN;
    gfx_clear(INK_WHITE);
    // Neither value has characters this format would need escaped.
    snprintf(code, sizeof(code), "WIFI:T:WPA;S:%s;P:%s;;", c->network, c->password);
    snprintf(second, sizeof(second), tr("Password: %s"), c->password);
    // Without its label rather than cut short.
    if (gfx_text_width(&FONT_15, second) > width) snprintf(second, sizeof(second), "%s", c->password);
    step(MARGIN, width, "1", code, c->network, second);
    gfx_dotted(half - MARGIN / 2, 4, gfx_height() - 8, true, INK_BLACK);
    snprintf(code, sizeof(code), "http://%s/", c->address);
    snprintf(first, sizeof(first), "http://%s", c->address);
    snprintf(second, sizeof(second), "PIN: %s", c->pin);
    step(half + MARGIN, width, "2", code, first, second);
}
