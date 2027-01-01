// seeed_studio/shared/epaper_app/ui/page_station.c
// Purpose:
//   The Station page: Sun & Moon, Derived, Records and Wind Rose.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "format/astronomy.h"
#include "format/derived.h"
#include "format/i18n.h"
#include "format/unit_preferences.h"
#include "ui/gfx.h"
#include "ui/pages.h"
#include "ui/text_format.h"

// Distance between rows, pixels.
#define ROW_HEIGHT 23
// Raw temperature unit.
#define CELSIUS "\xC2\xB0" "C"
// Radius of the moon, pixels.
#define MOON_RADIUS 34
// Radius of the wind rose, pixels.
#define ROSE_RADIUS 80
// Fraction of each sector a wedge fills; the rest is a gap.
#define WEDGE_FILL 0.85
// Pi; not guaranteed by strict C11's math.h.
#define PI 3.14159265358979

// Pixels inked out of every 4 for each speed band: one hue, light to dark,
// with the strongest band in solid black.
static const int BAND_DENSITY[WIND_ROSE_BANDS] = {1, 2, 3, 4, 4};

// A card being filled from the top down.
typedef struct {
    int x, w;  // left edge and width
    int y;     // baseline of the next row
} card_t;

// Starts a card with its title. x, y: top left corner. w: width.
// english: title. Returns: the card.
static card_t card(int x, int y, int w, const char *english)
{
    gfx_text_fit(x, y + 24, w, &FONT_24, INK_BLACK, ALIGN_LEFT, tr(english));
    return (card_t){x, w, y + 52};
}

// Adds a row: label left, value right. label: English or already translated.
// value: translated. Returns: nothing (void).
static void row(card_t *k, const char *label, const char *value)
{
    int value_width = gfx_text_width(&FONT_18, value);
    if (value_width > k->w * 2 / 3) value_width = k->w * 2 / 3;
    gfx_text_fit(k->x, k->y, k->w - value_width - 10, &FONT_18, INK_BLACK, ALIGN_LEFT, tr(label));
    gfx_text_fit(k->x + k->w, k->y, value_width, &FONT_18, INK_BLACK, ALIGN_RIGHT, value);
    k->y += ROW_HEIGHT;
}

// Adds a small note of up to two lines. text: translated. Returns: nothing (void).
static void note(card_t *k, const char *text)
{
    k->y += FONT_15.line_height * gfx_text_wrap(k->x, k->y, k->w, 2, &FONT_15, INK_BLACK, ALIGN_LEFT, text);
}

// Adds a rise and a set row, or a note if the body never crosses the horizon.
// e: the day's events. name: used in that case. rise/set: row labels.
// offset: seconds east of UTC. Returns: nothing (void).
static void rise_set(card_t *k, const astronomy_rise_set_t *e, const char *name, const char *rise, const char *set, long offset)
{
    if (e->up_all_day || e->down_all_day) {
        char line[96];
        snprintf(line, sizeof(line), "%s: %s", tr(name), tr(e->up_all_day ? "Up all day" : "Down all day"));
        note(k, line);
        k->y += 4;
        return;
    }
    char text[8] = "-";
    if (e->has_rise) text_time(e->rise, offset, text, sizeof(text));
    row(k, rise, text);
    strcpy(text, "-");
    if (e->has_set) text_time(e->set, offset, text, sizeof(text));
    row(k, set, text);
}

// A date without its year. t: Unix seconds. Returns: nothing (void).
static void short_date(time_t t, long offset, char *out, size_t size)
{
    time_t local = t + offset;
    struct tm tm;
    gmtime_r(&local, &tm);
    i18n_format_month_day(tm.tm_mon, tm.tm_mday, -1, out, size);
}

// The Sun & Moon card. x, y, w: its place. Returns: nothing (void).
static void sun_moon(int x, int y, int w, const snapshot_t *s, const page_context_t *c)
{
    astronomy_day_summary_t a;
    astronomy_summary(s->latitude, s->longitude, c->now, s->utc_offset_s, &a);
    card_t k = card(x, y, w, "Sun & Moon");
    k.w = w - 136;
    char text[48];
    rise_set(&k, &a.sun, "Sun", "Sunrise", "Sunset", s->utc_offset_s);
    if (a.has_day_length) {
        snprintf(text, sizeof(text), tr("%ldh %02ldm"), a.day_length_s / 3600, a.day_length_s % 3600 / 60);
        row(&k, "Day length", text);
    }
    rise_set(&k, &a.moon, "Moon", "Moonrise", "Moonset", s->utc_offset_s);
    short_date(a.next_full, s->utc_offset_s, text, sizeof(text));
    row(&k, "Full moon", text);
    short_date(a.next_new, s->utc_offset_s, text, sizeof(text));
    row(&k, "New moon", text);

    // A pixel is lit when it lies past the terminator, cos(elongation) times the half-chord.
    const int cx = x + w - 64, cy = y + 76;
    const double edge = cos(a.phase.elongation * PI / 180);
    gfx_disc(cx, cy, MOON_RADIUS + 2, INK_BLACK);
    for (int dy = -MOON_RADIUS; dy <= MOON_RADIUS; dy++) {
        for (int dx = -MOON_RADIUS; dx <= MOON_RADIUS; dx++) {
            double u = (double)dx / MOON_RADIUS, v = (double)dy / MOON_RADIUS;
            if (u * u + v * v <= 1 && (a.phase.waxing ? u : -u) > edge * sqrt(1 - v * v)) {
                gfx_pixel(cx + dx, cy + dy, INK_YELLOW);
            }
        }
    }
    int lines = gfx_text_wrap(cx, y + 136, 120, 2, &FONT_15, INK_BLACK, ALIGN_CENTER, tr(a.phase.name));
    snprintf(text, sizeof(text), tr("%d%% lit"), (int)lround(a.phase.illumination * 100));
    gfx_text_fit(cx, y + 136 + lines * FONT_15.line_height, 132, &FONT_15, INK_BLACK, ALIGN_CENTER, text);
}

// "heating / cooling" degree days in the user's unit.
// heating, cooling: degree days in °C. Returns: nothing (void).
static void degree_days(double heating, double cooling, char *out, size_t size)
{
    double k = unit_preferences_get().temperature == UNIT_TEMPERATURE_FAHRENHEIT ? 9.0 / 5.0 : 1.0;
    snprintf(out, size, "%.1f / %.1f", heating * k, cooling * k);
}

// The Derived card. x, y, w: its place. Returns: nothing (void).
static void derived(int x, int y, int w, const snapshot_t *s, const page_context_t *c)
{
    const snapshot_tile_t *air = snapshot_tile(s, "4097"), *humidity = snapshot_tile(s, "4098"), *wind = snapshot_tile(s, "4105");
    const bool range = air != NULL && (air->flags & SNAPSHOT_TILE_HAS_RANGE);
    double v;
    const bool heat = air && humidity && derived_heat_index_c((double)air->value, (double)humidity->value, &v);
    const bool chill = air && wind && derived_wind_chill_c((double)air->value, (double)wind->value, &v);
    if (!heat && !chill && !range && s->records.day_count == 0) return;
    card_t k = card(x, y, w, "Derived");
    char text[48];
    if (air && humidity && derived_heat_index_c((double)air->value, (double)humidity->value, &v)) {
        text_value_unit("4097", v, CELSIUS, text, sizeof(text));
        row(&k, "Heat index", text);
    }
    if (air && wind && derived_wind_chill_c((double)air->value, (double)wind->value, &v)) {
        text_value_unit("4097", v, CELSIUS, text, sizeof(text));
        row(&k, "Wind chill", text);
    }
    if (range) {
        double heating, cooling;
        derived_degree_days((double)air->low, (double)air->high, &heating, &cooling);
        degree_days(heating, cooling, text, sizeof(text));
        row(&k, "Deg. days 24h", text);
    }
    if (s->records.day_count > 0) {
        degree_days(s->records.month_heating, s->records.month_cooling, text, sizeof(text));
        row(&k, "Deg. days month", text);
    }
    if (range && s->has_position) {
        time_t local = c->now + s->utc_offset_s;
        struct tm tm;
        gmtime_r(&local, &tm);
        snprintf(text, sizeof(text), tr("%.1f mm/day"),
                 derived_hargreaves_et0((double)air->low, (double)air->high, s->latitude, tm.tm_yday + 1));
        row(&k, "ET0", text);
    }
    note(&k, tr(unit_preferences_get().temperature == UNIT_TEMPERATURE_FAHRENHEIT
                    ? "Degree days: heating / cooling, \302\260F, 65 \302\260F base."
                    : "Degree days: heating / cooling, \302\260C, 18.3 \302\260C base."));
}

// Adds one record row, if there is one. label: English, with "%s" for the date.
// id/raw_unit: for units. today: local day number. Returns: nothing (void).
static void record(card_t *k, const day_record_entry_t *e, const char *label, const char *id, const char *raw_unit, int32_t today)
{
    if (!e->valid) return;
    char day[32], text[64], value[32];
    day_records_format_day(e->day, today, day, sizeof(day));
    snprintf(text, sizeof(text), tr(label), day);
    text_value_unit(id, e->value, raw_unit, value, sizeof(value));
    row(k, text, value);
}

// The Records card. x, y, w: its place. Returns: nothing (void).
static void records(int x, int y, int w, const snapshot_t *s, const page_context_t *c)
{
    const station_records_t *r = &s->records;
    if (r->day_count == 0) return;
    const int32_t today = day_records_day_number(c->now, s->utc_offset_s);
    card_t k = card(x, y, w, "Records");
    record(&k, &r->high, "High (%s)", "4097", CELSIUS, today);
    record(&k, &r->low, "Low (%s)", "4097", CELSIUS, today);
    record(&k, &r->gust, "Gust (%s)", "4191", "m/s", today);
    record(&k, &r->wettest, "Wettest (%s)", "4213", "mm", today);
    char day[32], text[96];
    day_records_format_day(r->since_day, today, day, sizeof(day));
    snprintf(text, sizeof(text), tr(r->day_count == 1 ? "%d day since %s." : "%d days since %s."), r->day_count, day);
    note(&k, text);
}

// The ink of a speed band's pattern at one pixel.
// band: 0..WIND_ROSE_BANDS-1. x, y: panel position. colour: whether the panel
// has more than black and white. Returns: the ink.
static ink_t band_ink(int band, int x, int y, bool colour)
{
    static const int ORDER[2][2] = {{0, 2}, {3, 1}};
    // Without blue the two fastest bands would both be solid: stripe the last.
    if (!colour && band == WIND_ROSE_BANDS - 1) return (x + y) % 6 < 3 ? INK_BLACK : INK_WHITE;
    if (ORDER[y & 1][x & 1] >= BAND_DENSITY[band]) return INK_WHITE;
    return band == WIND_ROSE_BANDS - 1 ? INK_BLACK : INK_BLUE;
}

// The Wind Rose card. x, y, w: its place. s: the data. colour: as for
// band_ink(). Returns: nothing (void).
static void wind_rose(int x, int y, int w, const snapshot_t *s, bool colour)
{
    const wind_rose_t *rose = &s->rose;
    const int prevailing = wind_rose_prevailing_sector(rose);
    if (prevailing < 0) return;
    card_t k = card(x, y, w, "Wind Rose 24h");
    int most = 1;
    for (int i = 0; i < WIND_ROSE_SECTORS; i++) {
        int total = 0;
        for (int b = 0; b < WIND_ROSE_BANDS; b++) total += rose->counts[i][b];
        if (total > most) most = total;
    }
    const int cx = x + w - ROSE_RADIUS - 4, cy = y + 118;
    const double sector_width = 360.0 / WIND_ROSE_SECTORS;
    for (int dy = -ROSE_RADIUS; dy <= ROSE_RADIUS; dy++) {
        for (int dx = -ROSE_RADIUS; dx <= ROSE_RADIUS; dx++) {
            const double distance = sqrt(dx * dx + dy * dy) / ROSE_RADIUS;
            if (distance > 1) continue;
            const double bearing = fmod(atan2(dx, -dy) * 180 / PI + 360, 360);
            const int sector = (int)((bearing + sector_width / 2) / sector_width) % WIND_ROSE_SECTORS;
            const double off = fabs(fmod(bearing - sector * sector_width + 540, 360) - 180);
            bool wedge = false;
            double reach = 0;
            for (int b = 0; b < WIND_ROSE_BANDS && !wedge && off <= sector_width / 2 * WEDGE_FILL; b++) {
                reach += (double)rose->counts[sector][b] / most;
                if (rose->counts[sector][b] > 0 && distance <= reach) {
                    gfx_pixel(cx + dx, cy + dy, band_ink(b, cx + dx, cy + dy, colour));
                    wedge = true;
                }
            }
            if (!wedge && (distance > 1 - 1.2 / ROSE_RADIUS || (fabs(distance - 0.5) < 0.5 / ROSE_RADIUS && (dx + dy) % 3 == 0))) {
                gfx_pixel(cx + dx, cy + dy, INK_BLACK);
            }
        }
    }
    gfx_text(cx, cy - ROSE_RADIUS - 4, &FONT_15, INK_BLACK, ALIGN_CENTER, tr("N"));

    k.w = w - 2 * ROSE_RADIUS - 18;
    char text[48];
    row(&k, "Prevailing", tr(WIND_ROSE_SECTOR_NAMES[prevailing]));
    snprintf(text, sizeof(text), "%ld%%", lround(100.0 * rose->calm / rose->total));
    row(&k, "Calm", text);
    k.y += 2;
    for (int b = 0; b < WIND_ROSE_BANDS; b++) { // legend: each band's lowest speed
        for (int j = 0; j < 14; j++) {
            for (int i = 0; i < 26; i++) {
                bool frame = i == 0 || j == 0 || i == 25 || j == 13;
                gfx_pixel(k.x + i, k.y - 13 + j, frame ? INK_BLACK : band_ink(b, k.x + i, k.y - 13 + j, colour));
            }
        }
        double v;
        const char *unit;
        unit_preferences_apply("4105", WIND_ROSE_BAND_EDGES_MPS[b], "m/s", &v, &unit);
        snprintf(text, sizeof(text), "%.0f+ %s", v, unit);
        gfx_text(k.x + 34, k.y, &FONT_15, INK_BLACK, ALIGN_LEFT, text);
        k.y += 20;
    }
}

// See pages.h.
void page_station_draw(int top, const snapshot_t *s, const page_context_t *c)
{
    const int w = GFX_WIDTH / 2 - 28, right = GFX_WIDTH / 2 + 14, lower = top + 222;
    if (s->has_position) sun_moon(14, top, w, s, c);
    derived(right, top, w, s, c);
    records(14, lower, w, s, c);
    wind_rose(right, lower, w, s, c->profile->inks > 2);
    gfx_rect(GFX_WIDTH / 2, top, 1, GFX_HEIGHT - top, INK_BLACK);
    gfx_rect(0, lower - 3, GFX_WIDTH, 1, INK_BLACK);
}
