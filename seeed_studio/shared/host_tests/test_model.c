// seeed_studio/shared/host_tests/test_model.c
// Purpose:
//   Host unit tests for the pure modules: time parsing, forecast, alerts, schedule, preferences and snapshot.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "model/captive_dns.h"
#include "format/forecast.h"
#include "format/iso_time.h"
#include "format/nws_alerts.h"
#include "model/prefs.h"
#include "model/schedule.h"
#include "model/sensor_math.h"
#include "model/snapshot.h"
#include "model/tiles.h"
#include "model/settings_form.h"
#include "model/web_form.h"
#include "net/position.h"
#include "ui/gfx.h"
#include "ui/settings_html.h"
#include "ui/web_page.h"
#include "reterminal/main/profile.h"
#include "xiao29/main/profile.h"
#include "xiao75/main/profile.h"

// Failed checks so far.
static int s_failures = 0;
// Counts and prints a failure unless the condition is true.
#define OK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); s_failures++; } } while (0)
// Counts and prints a failure unless a and b are within d.
#define NEAR(a, b, d) OK(fabs((double)(a) - (double)(b)) <= (d))

// Whether two printf formats take the same arguments. a, b: the formats. Returns: true if so.
static bool same_specifiers(const char *a, const char *b)
{
    for (;;) {
        a += strcspn(a, "%");
        b += strcspn(b, "%");
        if (*a == '\0' || *b == '\0') return *a == *b;
        const size_t n = a[1] == '%' ? 2 : strcspn(a, "dsf") + 1;
        if (strncmp(a, b, n) != 0) return false;
        a += n;
        b += n;
    }
}

// Whether every font but the largest has all of a text's characters.
// text: UTF-8 of up to three bytes a character. Returns: true if so.
static bool drawable(const char *text)
{
    static const font_t *const FONTS[] = {&FONT_15, &FONT_18, &FONT_24, &FONT_36};
    while (*text != '\0') {
        char one[4] = "";
        const size_t length = (uint8_t)*text < 0x80 ? 1 : (uint8_t)*text < 0xE0 ? 2 : 3;
        memcpy(one, text, length);
        for (int i = 0; i < 4; i++) {
            if (gfx_text_width(FONTS[i], one) == 0) return false;
        }
        text += length;
    }
    return true;
}

// Time parsing. Takes no arguments. Returns: nothing.
static void test_iso_time(void)
{
    time_t t = 0;
    int32_t day = 0;
    OK(iso_time_parse("2024-02-29T00:00:00Z", &t, &day) && t == 1709164800 && day == 19782);
    OK(iso_time_parse("2026-12-26T23:00:00-08:00", &t, &day) && t == 1798354800);
    OK(day == iso_time_days(2026, 12, 26)); // the date as written, not the UTC one
    OK(iso_time_parse("2026-12-26T05:30+05:30", &t, NULL) && t == 1798243200);
    OK(iso_time_parse("2026-12-26T00:00:00.123Z", &t, NULL) && t == 1798243200);
    OK(iso_time_parse("2026-12-26", &t, NULL) && t == 1798243200);
    OK(!iso_time_parse("", &t, NULL) && !iso_time_parse(NULL, &t, NULL) && !iso_time_parse("2026-13-01", &t, NULL));
    OK(!iso_time_parse("2026-12-26T25:00Z", &t, NULL) && !iso_time_parse("2026-12-26 junk", &t, NULL));
}

// Forecast icons and parsing. Takes no arguments. Returns: nothing.
static void test_forecast(void)
{
    OK(forecast_icon_for_text("Chance Showers And Thunderstorms", true) == FORECAST_ICON_STORM);
    OK(forecast_icon_for_text("Mostly Cloudy", false) == FORECAST_ICON_CLOUD_MOON);
    OK(forecast_icon_for_text("Partly Sunny", true) == FORECAST_ICON_CLOUD_SUN);
    OK(forecast_icon_for_text(NULL, false) == FORECAST_ICON_MOON);
    OK(forecast_icon_for_wmo(63, true) == FORECAST_ICON_RAIN && forecast_icon_for_wmo(1234, true) == FORECAST_ICON_SUN);

    char daily[64], hourly[64];
    OK(forecast_parse_nws_points("{\"properties\":{\"forecast\":\"https://a/f\",\"forecastHourly\":\"https://a/h\"}}", daily, hourly, 64));
    OK(strcmp(daily, "https://a/f") == 0 && strcmp(hourly, "https://a/h") == 0);
    OK(!forecast_parse_nws_points("{\"title\":\"Data Unavailable For Requested Point\"}", daily, hourly, 64));

    // 30 hourly periods from 08:00Z; `now` is 09:30Z, so the first is over.
    static char json[16384];
    size_t n = (size_t)snprintf(json, sizeof json, "{\"properties\":{\"periods\":[");
    for (int i = 0; i < 30; i++) {
        n += (size_t)snprintf(json + n, sizeof json - n,
            "%s{\"startTime\":\"2026-12-%02dT%02d:00:00+00:00\",\"isDaytime\":true,\"temperature\":%d,\"temperatureUnit\":\"F\","
            "\"probabilityOfPrecipitation\":{\"value\":%s},\"windSpeed\":\"5 to 10 mph\",\"windDirection\":\"SW\",\"shortForecast\":\"Rain\"}",
            i ? "," : "", 26 + (8 + i) / 24, (8 + i) % 24, 40 + i, i == 3 ? "80" : i == 1 ? "null" : "20");
    }
    snprintf(json + n, sizeof json - n, "]}}");
    time_t now = 0;
    iso_time_parse("2026-12-26T09:30:00Z", &now, NULL);
    forecast_t f = {0};
    OK(forecast_parse_nws_hourly(json, now, &f) && f.hour_count == FORECAST_HOURS);
    OK(f.hours[0].temp_f == 41 && f.hours[1].temp_f == 44 && f.hours[7].temp_f == 62);
    OK(f.hours[0].pop == 80 && f.hours[1].pop == 20); // the highest of the three hours
    OK(f.hours[0].wind_mph == 10 && strcmp(f.hours[0].wind_dir, "SW") == 0 && f.hours[0].icon == FORECAST_ICON_RAIN);
    OK(!forecast_parse_nws_hourly("not json", now, &f) && f.hour_count == 0);

    OK(forecast_parse_nws_daily("{\"properties\":{\"periods\":["
        "{\"startTime\":\"2026-12-26T18:00:00-08:00\",\"isDaytime\":false,\"temperature\":35,\"temperatureUnit\":\"F\",\"windSpeed\":\"5 mph\",\"windDirection\":\"N\",\"shortForecast\":\"Clear\"},"
        "{\"startTime\":\"2026-12-27T06:00:00-08:00\",\"isDaytime\":true,\"temperature\":10,\"temperatureUnit\":\"C\",\"windSpeed\":\"15 mph\",\"windDirection\":\"SSW\",\"shortForecast\":\"Snow\"},"
        "{\"startTime\":\"2026-12-27T18:00:00-08:00\",\"isDaytime\":false,\"temperature\":30,\"temperatureUnit\":\"F\",\"windSpeed\":\"5 mph\",\"windDirection\":\"N\",\"shortForecast\":\"Clear\"}]}}", &f));
    OK(f.day_count == 2 && f.days[0].high_f == FORECAST_NONE && f.days[0].low_f == 35 && f.days[0].icon == FORECAST_ICON_MOON);
    OK(f.days[1].high_f == 50 && f.days[1].low_f == 30 && f.days[1].icon == FORECAST_ICON_SNOW && f.days[1].wind_mph == 15);

    // Local times at UTC+1; the last hour is past the model's horizon.
    iso_time_parse("2026-12-26T09:10:00Z", &now, NULL);
    OK(forecast_parse_open_meteo("{\"utc_offset_seconds\":3600,\"hourly\":{\"time\":[\"2026-12-26T10:00\",\"2026-12-26T11:00\",\"2026-12-26T12:00\",\"2026-12-26T13:00\",\"2026-12-26T16:00\"],"
        "\"temperature_2m\":[40.4,41,42,43.6,null],\"weather_code\":[3,3,3,95,null],\"is_day\":[1,1,1,0,0],\"precipitation_probability\":[0,10,5,60,null],"
        "\"wind_speed_10m\":[5.2,5,5,9.9,null],\"wind_direction_10m\":[359,0,0,225,null]},"
        "\"daily\":{\"time\":[\"2026-12-26\",\"2026-12-27\"],\"weather_code\":[61,null],\"temperature_2m_max\":[45.5,null],\"temperature_2m_min\":[33.2,null],\"wind_speed_10m_max\":[12,null],\"wind_direction_10m_dominant\":[180,null]}}", now, &f));
    OK(f.hour_count == 2 && f.hours[0].time == 1798275600 && f.hours[0].temp_f == 40 && f.hours[0].pop == 10);
    OK(strcmp(f.hours[0].wind_dir, "N") == 0 && strcmp(f.hours[1].wind_dir, "SW") == 0 && f.hours[1].icon == FORECAST_ICON_STORM);
    OK(f.day_count == 1 && f.days[0].high_f == 46 && f.days[0].day == iso_time_days(2026, 12, 26));
    OK(!forecast_parse_open_meteo("{\"error\":true}", now, &f));
}

// Alert filtering and order. Takes no arguments. Returns: nothing.
static void test_alerts(void)
{
    time_t now = 0;
    iso_time_parse("2026-12-26T12:00:00Z", &now, NULL);
    nws_alerts_t a;
    OK(nws_alerts_parse("{\"features\":["
        "{\"properties\":{\"event\":\"Wind Advisory\",\"headline\":\"h\",\"severity\":\"Moderate\",\"onset\":\"2026-12-26T14:00:00Z\",\"ends\":\"2026-12-27T00:00:00Z\"}},"
        "{\"properties\":{\"event\":\"Wind Advisory\",\"headline\":\"h\",\"severity\":\"Moderate\"}},"
        "{\"properties\":{\"event\":\"Old\",\"severity\":\"Extreme\",\"ends\":\"2026-12-26T11:00:00Z\"}},"
        "{\"properties\":{\"event\":\"Gone\",\"severity\":\"Extreme\",\"messageType\":\"Cancel\"}},"
        "{\"properties\":{\"event\":\"  \",\"severity\":\"Extreme\"}},"
        "{\"properties\":{\"event\":\"Flood Watch\",\"severity\":\"Moderate\",\"onset\":\"2026-12-26T13:00:00Z\"}},"
        "{\"properties\":{\"event\":\"Statement\"}},"
        "{\"properties\":{\"event\":\"Storm Warning\",\"severity\":\"Severe\"}}]}", now, &a));
    OK(a.total == 4 && a.shown == 3);
    OK(strcmp(a.items[0].event, "Storm Warning") == 0 && strcmp(a.items[1].event, "Flood Watch") == 0);
    OK(strcmp(a.items[2].event, "Wind Advisory") == 0 && a.items[2].ends == 1798329600);
    // An unreadable answer isn't "no alerts": the ones already known must stay.
    OK(!nws_alerts_parse("oops", now, &a) && a.total == 4 && a.shown == 3);
    OK(!nws_alerts_parse("{\"status\":500}", now, &a) && a.total == 4);
    OK(!nws_alerts_parse("{\"features\":null}", now, &a) && a.total == 4);
    OK(nws_alerts_parse("{\"features\":[]}", now, &a) && a.total == 0 && a.shown == 0);
}

// Timing rules. Takes no arguments. Returns: nothing.
static void test_schedule(void)
{
    time_t noon = 1798286400; // 2026-12-26 12:00 UTC
    const refresh_t half = {30, 30};
    OK(schedule_fetch_interval_s(&half, true, noon, 0) == 300 && schedule_fetch_interval_s(&half, false, noon, 0) == 1800);
    OK(schedule_fetch_interval_s(&half, false, noon, 10 * 3600) == 3600);     // 22:00 local
    OK(schedule_fetch_interval_s(&half, false, noon, 10 * 3600 - 1) == 1800); // 21:59:59
    OK(schedule_fetch_interval_s(&half, false, noon, -6 * 3600 - 1) == 3600); // 05:59:59
    OK(schedule_fetch_interval_s(&half, false, noon, -6 * 3600) == 1800);     // 06:00
    OK(schedule_seconds_to_fetch(&half, false, noon, 0, 0) == 0 && schedule_seconds_to_fetch(&half, false, noon, 0, noon + 9) == 0);
    OK(schedule_seconds_to_fetch(&half, false, noon, 0, noon - 600) == 1200 && schedule_seconds_to_fetch(&half, false, noon, 0, noon - 9999) == 0);
    OK(schedule_should_draw(&half, true, false, false, noon, 0, 0) && !schedule_should_draw(&half, true, true, false, noon, 0, noon - 1649));
    OK(schedule_should_draw(&half, true, true, false, noon, 0, noon - 1650) && schedule_should_draw(&half, false, true, false, noon, 0, noon - 60));
    // 22:00 local, so hourly.
    OK(!schedule_should_draw(&half, true, true, false, noon, 36000, noon - 3449) && schedule_should_draw(&half, true, true, false, noon, 36000, noon - 3450));
    // A new alert doesn't wait, but needs a changed picture.
    OK(schedule_should_draw(&half, true, true, true, noon, 36000, noon - 60) && !schedule_should_draw(&half, true, false, true, noon, 0, noon - 60));
    nws_alerts_t before = {.shown = 1, .total = 1, .items = {{.event = "Wind Advisory", .ends = 5}}}, after = before;
    after.items[0].ends = 9;
    OK(!nws_alerts_has_new(&before, &after)); // only extended
    strcpy(after.items[0].event, "Flood Watch");
    OK(nws_alerts_has_new(&before, &after)); // one replaced by another
    after.shown = after.total = 0;
    OK(!nws_alerts_has_new(&before, &after) && nws_alerts_has_new(&after, &before)); // ended; issued
    before.shown = after.shown = NWS_ALERTS_MAX;
    before.total = NWS_ALERTS_MAX;
    after = before;
    after.total++;
    OK(nws_alerts_has_new(&before, &after)); // one more than fits
    OK(!schedule_should_draw(&half, false, false, false, noon, 0, noon - 3600) && schedule_should_draw(&half, false, false, false, noon, 0, noon - 86400));
    // The user's own intervals; at night never under an hour.
    const refresh_t own = {5, 240};
    OK(schedule_fetch_interval_s(&own, false, noon, 0) == 300 && schedule_fetch_interval_s(&own, false, noon, 36000) == 3600);
    OK(schedule_fetch_interval_s(&own, true, noon, 0) == 300);
    OK(schedule_refresh_interval_s(&own, true, noon, 0) == 14400 && schedule_refresh_interval_s(&own, true, noon, 36000) == 14400);
    OK(!schedule_should_draw(&own, true, true, false, noon, 0, noon - 14249) && schedule_should_draw(&own, true, true, false, noon, 0, noon - 14250));
    const refresh_t quick = {240, 5}; // a redraw at every fetch
    OK(schedule_should_draw(&quick, true, true, false, noon, 0, noon - 270));
    OK(schedule_refresh_valid(5) && schedule_refresh_valid(240) && !schedule_refresh_valid(0) && !schedule_refresh_valid(7) && !schedule_refresh_valid(-5));
    OK(schedule_battery_empty(false, 4) && !schedule_battery_empty(false, 5));
    OK(!schedule_battery_empty(true, 1) && !schedule_battery_empty(false, -1));
}

// Pairing settings. Takes no arguments. Returns: nothing.
static void test_prefs(void)
{
    static prefs_t p;
    const char *full = "{\"temperature\":\"celsius\",\"pressure\":\"hPa\",\"speed\":\"kph\",\"rain\":\"in\",\"tileOrder\":\"4105,4097\","
                       "\"hiddenTiles\":\"4099\",\"forecastModel\":\"ecmwf_ifs025\",\"windArrowConvention\":\"to\"}";
    OK(prefs_parse(full, strlen(full), &p));
    OK(p.units.temperature == UNIT_TEMPERATURE_CELSIUS && p.units.pressure == UNIT_PRESSURE_HPA);
    OK(p.units.speed == UNIT_SPEED_KPH && p.units.rain == UNIT_RAIN_INCHES && p.wind_arrows == WIND_ARROWS_TO);
    OK(strcmp(p.forecast_model, "ecmwf_ifs025") == 0 && strcmp(p.tile_order, "4105,4097") == 0 && strcmp(p.hidden, "4099") == 0);
    const char *odd = "{\"temperature\":\"kelvin\",\"speed\":7,\"forecastModel\":\"automatic\"}";
    OK(prefs_parse(odd, strlen(odd), &p));
    OK(p.units.temperature == UNIT_TEMPERATURE_CELSIUS && p.units.pressure == UNIT_PRESSURE_MMHG && p.units.speed == UNIT_SPEED_KNOTS && p.forecast_model[0] == '\0');
    OK(!prefs_parse("[1]", 3, &p) && !prefs_parse("", 0, &p) && !prefs_parse(full, 20, &p) && !prefs_parse(full, 513, &p));
    const char *cursor = "4097,,much_too_long_for_it,4105";
    char id[8];
    OK(prefs_next_id(&cursor, id, sizeof id) && strcmp(id, "4097") == 0);
    OK(prefs_next_id(&cursor, id, sizeof id) && strcmp(id, "4105") == 0);
    OK(!prefs_next_id(&cursor, id, sizeof id));
}

// Chart reduction. Takes no arguments. Returns: nothing.
static void test_snapshot(void)
{
    const time_t end = 1798286400;
    sensecap_history_point_t p[] = {{end - 90000, 500}, {end - 86399, 101000}, {end - 1200, 101325}, {end - 60, 100900}, {end, 101100}};
    static snapshot_t s;
    snapshot_series_build(p, 5, end, &s.series[0]);
    double v = 0;
    OK(snapshot_series_value(&s.series[0], 0, &v)); NEAR(v, 101000, 0.1);
    OK(!snapshot_series_value(&s.series[0], 1, &v));
    OK(snapshot_series_value(&s.series[0], 94, &v)); NEAR(v, 101325, 0.1);
    OK(snapshot_series_value(&s.series[0], 95, &v)); NEAR(v, 101100, 0.1); // the slot's last reading
    snapshot_series_build(p, 1, end, &s.series[0]);
    OK(!s.series[0].valid); // only a reading from before the window
    sensecap_history_point_t flat[] = {{end - 5000, 3}, {end, 3}};
    snapshot_series_build(flat, 2, end, &s.series[1]);
    OK(snapshot_series_value(&s.series[1], 95, &v)); NEAR(v, 3, 1e-6);

    sensecap_history_point_t d[] = {{end - 86000, 350}, {end - 85900, 10}, {end - 10, 90}}, w[] = {{end - 10, 6}};
    snapshot_arrows_build(d, 3, w, 1, end, &s);
    OK(s.arrow_count == 2 && s.arrows[0].degrees == 0 && s.arrows[0].band == -1 && s.arrows[0].slot == 0);
    OK(s.arrows[1].degrees == 90 && s.arrows[1].band == 2 && s.arrows[1].slot == SNAPSHOT_ARROWS - 1);
    s.tile_count = 1;
    strcpy(s.tiles[0].id, "4097");
    OK(snapshot_tile(&s, "4097") == &s.tiles[0] && snapshot_tile(&s, "4098") == NULL);
}

// Pixel packing, clipping and text. Takes no arguments. Returns: nothing.
static void test_gfx(void)
{
    // In black and white only white and yellow stay paper.
    OK(gfx_ink_black(INK_BLACK) && gfx_ink_black(INK_RED) && gfx_ink_black(INK_BLUE) && gfx_ink_black(INK_GREEN));
    OK(!gfx_ink_black(INK_WHITE) && !gfx_ink_black(INK_YELLOW));
    // A row for the black-and-white panel: a bit a pixel, leftmost highest, set for black.
    static uint8_t paper[GFX_BYTES];
    uint8_t bits[GFX_WIDTH / 8];
    memset(paper, INK_WHITE << 4 | INK_WHITE, sizeof(paper));
    paper[GFX_WIDTH / 2] = INK_BLACK << 4 | INK_YELLOW; // row 1, pixels 0 and 1
    paper[GFX_WIDTH - 1] = INK_WHITE << 4 | INK_RED;    // row 1, the last pixel
    gfx_row_bits(paper, 1, bits);
    OK(bits[0] == 0x80 && bits[GFX_WIDTH / 8 - 1] == 0x01 && bits[1] == 0);
    gfx_row_bits(paper, 0, bits);
    OK(bits[0] == 0 && bits[GFX_WIDTH / 8 - 1] == 0);
    static uint8_t picture[GFX_BYTES];
    gfx_set_target(picture, GFX_WIDTH, GFX_HEIGHT);
    gfx_clear(INK_WHITE);
    uint8_t bmp[GFX_BMP_HEADER];
    gfx_bmp_header(bmp, 6);
    OK(memcmp(bmp, "BM\x76\xEE\x02", 5) == 0 && bmp[10] == GFX_BMP_HEADER && bmp[28] == 4);
    OK(picture[0] == 0x11 && picture[GFX_BYTES - 1] == 0x11);
    uint32_t blank = gfx_hash();
    gfx_pixel(0, 0, INK_GREEN); // the left pixel goes in the high half
    gfx_pixel(1, 0, INK_BLUE);
    gfx_pixel(GFX_WIDTH - 1, GFX_HEIGHT - 1, INK_RED);
    OK(picture[0] == 0x65 && picture[GFX_BYTES - 1] == 0x13);
    OK(gfx_get(0, 0) == INK_GREEN && gfx_get(1, 0) == INK_BLUE && gfx_hash() != blank);
    gfx_clear(INK_WHITE);
    gfx_pixel(-1, 5, INK_RED);
    gfx_pixel(GFX_WIDTH, 5, INK_RED);
    gfx_pixel(5, GFX_HEIGHT, INK_RED);
    OK(gfx_hash() == blank);
    OK(gfx_text_width(&FONT_18, "\xC3\xA9") > 0 && gfx_text_width(&FONT_18, "\xF0\x9F\x98\x80") == 0);
    OK(gfx_text_width(&FONT_18, "a\xC3") == gfx_text_width(&FONT_18, "a")); // cut mid-character
    OK(gfx_text_wrap(0, 50, 100, 2, &FONT_18, INK_BLACK, ALIGN_LEFT, "one two three four five six seven") == 2);
    OK(gfx_text_wrap(0, 50, 60, 3, &FONT_18, INK_BLACK, ALIGN_LEFT, "Windgeschwindigkeit") == 1);
    bool inside = true;
    for (int x = 100; x < 200; x++) {
        for (int y = 0; y < 100; y++) inside = inside && gfx_get(x, y) == INK_WHITE;
    }
    OK(inside); // nothing drawn past the width asked for
}

// A small, four-colour screen mounted on its side. Takes no arguments. Returns: nothing.
static void test_small_gfx(void)
{
    const int width = 296, height = 128;
    for (int i = INK_BLACK; i <= INK_GREEN; i++) {
        const ink_t ink = (ink_t)i;
        OK(gfx_ink_shown(ink, 6) == ink);
        OK(gfx_ink_shown(ink, 4) == (ink == INK_BLUE || ink == INK_GREEN ? INK_BLACK : ink));
        OK(gfx_ink_shown(ink, 2) == (gfx_ink_black(ink) ? INK_BLACK : INK_WHITE));
    }
    // Exactly as big as the picture, so the sanitizer catches anything written past it.
    uint8_t *picture = malloc((size_t)(width * height / 2));
    gfx_set_target(picture, width, height);
    OK(gfx_width() == width && gfx_height() == height && gfx_bytes() == 18944);
    gfx_clear(INK_WHITE);
    const uint32_t blank = gfx_hash();
    gfx_pixel(width, 5, INK_RED);
    gfx_pixel(5, height, INK_RED);
    OK(gfx_hash() == blank);
    uint8_t bmp[GFX_BMP_HEADER];
    gfx_bmp_header(bmp, 4);
    OK(memcmp(bmp, "BM\x76\x4A\x00", 5) == 0 && bmp[18] == 0x28 && bmp[19] == 1); // 296 wide
    OK(memcmp(bmp + 54 + 4 * INK_BLUE, bmp + 54 + 4 * INK_BLACK, 3) == 0);

    // The panel's rows are the picture's columns, from the bottom up, two bits a pixel.
    uint8_t row[32];
    gfx_pixel(0, 0, INK_RED);
    gfx_pixel(0, height - 1, INK_BLUE);
    gfx_pixel(width - 1, height - 1, INK_YELLOW);
    gfx_portrait_row(picture, width, height, 0, row);
    OK(row[0] == 0x15 && row[1] == 0x55 && row[31] == 0x57);
    gfx_portrait_row(picture, width, height, width - 1, row);
    OK(row[0] == 0x95 && row[31] == 0x55);
    free(picture);
}

// A saved order for test_tiles(): wind, then air quality.
// id: tile ID. Returns: its position, or -1.
static int saved_rank(const char *id)
{
    return strcmp(id, "4105") == 0 ? 0 : strcmp(id, "air_quality") == 0 ? 1 : -1;
}

// Hidden tiles for test_tiles(): the temperature and light.
// id: tile ID. Returns: true if hidden.
static bool is_hidden(const char *id)
{
    return strcmp(id, "4097") == 0 || strcmp(id, "4099") == 0;
}

// Tile order, hiding and overflow.
static void test_tiles(void)
{
    snapshot_tile_t tiles[] = {{.id = "indoor_humidity"}, {.id = "indoor_temp"}, {.id = "air_quality"}, {.id = "9999"},
                               {.id = "4099"},            {.id = "4105"},        {.id = "4098"},        {.id = "4097"}};
    const char *expected[] = {"4105", "air_quality", "4097", "4098", "9999", "indoor_temp", "indoor_humidity"};
    size_t n = tiles_arrange(tiles, 8, saved_rank, is_hidden);
    OK(n == 7);
    for (size_t i = 0; i < 7; i++) OK(strcmp(tiles[i].id, expected[i]) == 0);

    static snapshot_t s;
    snapshot_tile_t many[SNAPSHOT_TILES_MAX + 2] = {{.id = "1"}};
    strcpy(many[SNAPSHOT_TILES_MAX + 1].id, "4097");
    tiles_store(many, SNAPSHOT_TILES_MAX + 2, &s);
    OK(s.tile_count == SNAPSHOT_TILES_MAX && snapshot_tile(&s, "4097") != NULL && snapshot_tile(&s, "1") != NULL);
    tiles_store(many, 1, &s);
    OK(s.tile_count == 1);
}

// Battery level, SHT40 decoding and redraws after failures.
static void test_device(void)
{
    OK(battery_percent(0) == -1 && battery_percent(2499) == -1 && battery_percent(2500) == 0);
    OK(battery_percent(4300) == 100 && battery_percent(4200) == 100 && battery_percent(3820) == 50);
    OK(battery_percent(3805) == 45 && battery_percent(3000) == 0);
    bool falling = true;
    for (int mv = 2501; mv < 4300; mv++) falling = falling && battery_percent(mv) >= battery_percent(mv - 1);
    OK(falling);

    float c = 0, h = 0;
    // 0xBEEF has checksum 0x92, the datasheet's example.
    OK(sht4x_decode((const uint8_t[]){0xBE, 0xEF, 0x92, 0xBE, 0xEF, 0x92}, &c, &h));
    OK(fabsf(c - 85.523f) < 0.01f && fabsf(h - 87.231f) < 0.01f);
    OK(!sht4x_decode((const uint8_t[]){0xBE, 0xEF, 0x92, 0xBE, 0xEE, 0x92}, &c, &h));

    char position[POSITION_BYTES];
    OK(strcmp(position_format(39.7456, -97.0892, position), "39.7456,-97.0892") == 0);
    OK(strcmp(position_format(40.10004, -100, position), "40.1,-100") == 0);
    OK(strcmp(position_format(-0.00001, 0, position), "-0,0") == 0);
    // Positions that can't exist give nothing, rather than overrunning the buffer.
    OK(strcmp(position_format(1e40, 1e40, position), "") == 0 && strcmp(position_format(0, NAN, position), "") == 0);
    OK(strcmp(position_format(-90, -180, position), "-90,-180") == 0 && strcmp(position_format(90.1, 0, position), "") == 0);

    OK(!schedule_should_draw_failure(2, false, 1000, 900) && schedule_should_draw_failure(3, false, 1000, 900));
    OK(!schedule_should_draw_failure(4, true, 1000, 900) && schedule_should_draw_failure(4, true, 90000, 900));
    OK(schedule_should_draw_failure(1, false, 1000, 0)); // nothing on the screen yet
}

// The choice of charts. Takes no arguments. Returns: nothing.
static void test_charts(void)
{
    char text[CHARTS_TEXT_MAX];
    charts_t c = charts_default();
    charts_format(&c, text);
    OK(strcmp(text, "4097,4101,4213,4105") == 0);
    c = charts_parse("4190,9999,4190,,4099"); // unknown and repeated ones dropped
    OK(c.count == 2 && c.kind[0] == CHART_UV && c.kind[1] == CHART_LIGHT);
    OK(charts_parse("4097,4098,4101,4213,4105").count == CHARTS_MAX);
    OK(charts_parse("").count == 0);
}

// What write_settings() writes: the settings, and whose they are.
typedef struct {
    web_settings_t settings;
    const board_profile_t *profile;
} own_settings_t;

// Writes an e-paper display's part of the settings page; see html_part_t.
// page: the page. context: an own_settings_t. Returns: nothing.
static void write_settings(html_t *page, const void *context)
{
    const own_settings_t *own = context;
    settings_html_write(page, &own->settings, own->profile);
}

// Writes its part of the setup page. page: the page. context: a page_order_t. Returns: nothing.
static void write_pages(html_t *page, const void *context)
{
    settings_html_write_pages(page, context);
}

// The web page's rules and HTML. Takes no arguments. Returns: nothing.
static void test_web(void)
{
    char v[16];
    OK(web_form_value("a=1&ssid=My+Caf%C3%A9%26&b=", "ssid", v, sizeof v) && strcmp(v, "My Caf\xC3\xA9&") == 0);
    OK(web_form_value("a=1&b=", "b", v, sizeof v) && v[0] == '\0');
    OK(!web_form_value("xssid=1", "ssid", v, sizeof v) && !web_form_value("", "a", v, sizeof v));
    OK(!web_form_value("a=%", "a", v, sizeof v) && !web_form_value("a=%4", "a", v, sizeof v));
    OK(!web_form_value("a=%zz", "a", v, sizeof v) && !web_form_value("a=x%00y", "a", v, sizeof v));
    OK(web_form_value("a=123456789012345", "a", v, sizeof v) && !web_form_value("a=1234567890123456", "a", v, sizeof v));

    web_settings_t s = {.units = {UNIT_TEMPERATURE_FAHRENHEIT, UNIT_PRESSURE_INHG, UNIT_SPEED_KNOTS, UNIT_RAIN_MM},
                        .model = "gfs_seamless", .charts = charts_default(), .refresh = {30, 30}};
    OK(!web_form_settings("temperature=celsius&chart1=&chart2=", &s) && s.units.temperature == UNIT_TEMPERATURE_FAHRENHEIT);
    // A small screen's form has no charts, and must leave the saved ones be.
    web_settings_t small = s;
    OK(web_form_settings("temperature=celsius&refresh_usb=15", &small) && small.units.temperature == UNIT_TEMPERATURE_CELSIUS);
    OK(small.refresh.usb == 15 && memcmp(&small.charts, &s.charts, sizeof(s.charts)) == 0);
    OK(web_form_settings("temperature=celsius&pressure=bogus&speed=kph&chart1=&chart2=4190&chart3=4190&chart4=4097", &s));
    OK(s.units.temperature == UNIT_TEMPERATURE_CELSIUS && s.units.pressure == UNIT_PRESSURE_INHG && s.units.speed == UNIT_SPEED_KPH);
    OK(s.charts.count == 2 && s.charts.kind[0] == CHART_UV && s.charts.kind[1] == CHART_TEMPERATURE);
    OK(strcmp(s.model, "gfs_seamless") == 0); // not in the form
    OK(web_form_settings("model=icon_seamless&chart1=4097", &s) && strcmp(s.model, "icon_seamless") == 0);
    OK(web_form_settings("model=bogus&chart1=4097", &s) && strcmp(s.model, "icon_seamless") == 0);
    OK(web_form_settings("model=&chart1=4097", &s) && s.model[0] == '\0');

    OK(web_form_settings("refresh_battery=60&refresh_usb=5&chart1=4097", &s) && s.refresh.battery == 60 && s.refresh.usb == 5);
    OK(web_form_settings("refresh_battery=1&refresh_usb=x&chart1=4097", &s) && s.refresh.battery == 60 && s.refresh.usb == 5);

    // Always on starts off, and a form without the field leaves it be.
    OK(!s.always_on);
    OK(web_form_settings("always_on=1&chart1=4097", &s) && s.always_on);
    OK(web_form_settings("chart1=4097", &s) && s.always_on);
    OK(web_form_settings("always_on=x&chart1=4097", &s) && s.always_on);
    OK(web_form_settings("always_on=0&chart1=4097", &s) && !s.always_on);

    OK(web_pin_valid("0000") && web_pin_valid("9341"));
    OK(!web_pin_valid("") && !web_pin_valid("123") && !web_pin_valid("12345") && !web_pin_valid("12a4") && !web_pin_valid(" 123"));
    OK(web_wifi_valid("net", "") && web_wifi_valid("net", "12345678"));
    OK(!web_wifi_valid("", "12345678") && !web_wifi_valid("net", "1234567"));
    OK(!web_wifi_valid("123456789012345678901234567890123", ""));
    OK(web_pin_wait_s(0) == 0 && web_pin_wait_s(4) == 0 && web_pin_wait_s(5) == 60 && web_pin_wait_s(6) == 120);
    OK(web_pin_wait_s(11) == 3600 && web_pin_wait_s(4000000000u) == 3600);

    sensecap_credentials_t c = {"0000000000000000", "OLD", "OLDKEY"};
    OK(web_form_station("eui=+2cf7f1c0aabbccdd%0A&app_id=+ID1+&api_key=%09K%2B%2Fy+", &c));
    OK(strcmp(c.device_eui, "2CF7F1C0AABBCCDD") == 0 && strcmp(c.api_id, "ID1") == 0 && strcmp(c.api_key, "K+/y") == 0);
    OK(web_form_station("eui=2CF7F1C0AABBCCDD&app_id=ID2&api_key=", &c) && strcmp(c.api_id, "ID2") == 0 && strcmp(c.api_key, "K+/y") == 0);
    const sensecap_credentials_t kept = c;
    OK(!web_form_station("eui=2CF7F1C0AABBCCD&app_id=X&api_key=Y", &c) && !web_form_station("eui=2CF7F1C0AABBCCDG&app_id=X&api_key=Y", &c));
    OK(!web_form_station("eui=2CF7F1C0AABBCCDD&app_id=&api_key=Y", &c) && !web_form_station("eui=2CF7F1C0AABBCCDD&app_id=a%3Ab&api_key=Y", &c));
    OK(!web_form_station("eui=2CF7F1C0AABBCCDD&app_id=a+b&api_key=Y", &c) && !web_form_station("eui=2CF7F1C0AABBCCDD&app_id=X&api_key=a%0D%0Ab", &c));
    OK(!web_form_station("eui=2CF7F1C0AABBCCDD&app_id=X", &c) && memcmp(&c, &kept, sizeof c) == 0);
    c.api_key[0] = '\0';
    OK(!web_form_station("eui=2CF7F1C0AABBCCDD&app_id=X&api_key=", &c)); // no key to keep

    // A query for a.bc, type A then AAAA, with an extra record that the reply drops.
    uint8_t dns[CAPTIVE_DNS_MAX] = {0x12, 0x34, 1, 0, 0, 1, 0, 0, 0, 0, 0, 1, 1, 'a', 2, 'b', 'c', 0, 0, 1, 0, 1, 0, 0, 41};
    const uint8_t address[4] = {192, 168, 71, 1};
    uint32_t raw_address;
    memcpy(&raw_address, address, 4);
    OK(captive_dns_reply(dns, 25, raw_address) == 22 + 16);
    OK(dns[0] == 0x12 && dns[1] == 0x34 && dns[2] == 0x85 && dns[3] == 0x80 && dns[5] == 1 && dns[7] == 1 && dns[11] == 0);
    OK(dns[22] == 0xC0 && dns[23] == 12 && dns[33] == 4 && memcmp(dns + 34, address, 4) == 0);
    OK(captive_dns_reply(dns, 38, raw_address) == 0); // a response isn't answered
    dns[2] = 1, dns[7] = 0, dns[19] = 28;
    OK(captive_dns_reply(dns, 22, raw_address) == 22 && dns[7] == 0);
    dns[2] = 1;
    OK(captive_dns_reply(dns, 21, raw_address) == 0 && captive_dns_reply(dns, 11, raw_address) == 0); // cut short
    dns[12] = 0xC0;
    OK(captive_dns_reply(dns, 22, raw_address) == 0);
    memset(dns, 63, sizeof(dns)); // a name that never ends
    dns[2] = dns[4] = 0, dns[5] = 1;
    OK(captive_dns_reply(dns, sizeof(dns), raw_address) == 0);

    static char html[WEB_PAGE_MAX];
    page_order_t order = page_order_parse("2031"); // Charts, Dashboard, Station, Forecast
    char digits[PAGE_ORDER_COUNT + 1];
    page_order_format(&order, digits);
    OK(strcmp(digits, "2031") == 0 && page_order_position(&order, 3) == 2 && page_order_position(&order, 4) == 4);
    OK(page_order_turn(&order, 2, 1) == 0 && page_order_turn(&order, 1, 1) == 4 && page_order_turn(&order, 4, 1) == 2);
    OK(page_order_turn(&order, 2, -1) == 4 && page_order_turn(&order, 0, 12) == 1 && page_order_turn(&order, 0, -11) == 2);
    order = page_order_small(); // Dashboard, Station, Forecast and About, without Charts
    OK(page_order_turn(&order, 0, 1) == 3 && page_order_turn(&order, 3, 1) == 1 && page_order_turn(&order, 1, 1) == 4);
    OK(page_order_turn(&order, 4, 1) == 0 && page_order_turn(&order, 0, -1) == 4 && page_order_position(&order, 4) == 3);
    const char *const BAD_ORDERS[] = {"", "0", "0012", "0124", "01234", "012/"};
    for (size_t i = 0; i < sizeof(BAD_ORDERS) / sizeof(BAD_ORDERS[0]); i++) {
        const page_order_t fallback = page_order_parse(BAD_ORDERS[i]), usual = page_order_default();
        OK(memcmp(&fallback, &usual, sizeof(usual)) == 0);
    }
    // Chinese: tags, dates, and a table that is sorted, complete, keeps the
    // specifiers and only uses characters the fonts have.
    OK(i18n_lang_from_tag("zh") == I18N_ZH && i18n_lang_from_tag("zh-CN") == I18N_ZH && i18n_lang_from_tag("zh-Hans-CN") == I18N_ZH);
    OK(i18n_lang_from_tag("zh-TW") == I18N_EN && i18n_lang_from_tag("zh-Hant-HK") == I18N_EN && i18n_lang_from_tag("zh_hk") == I18N_EN);
    for (int i = 0; i < I18N_LANG_COUNT; i++) OK((int)i18n_lang_from_tag(i18n_lang_tag((i18n_lang_t)i)) == i);
    i18n_set_language(I18N_ZH);
    char date[32];
    i18n_format_month_day(9, 4, 2024, date, sizeof(date));
    OK(strcmp(date, "2024\345\271\26410\346\234\2104\346\227\245") == 0);
    for (size_t i = 1; i < I18N_CHINESE_COUNT; i++) OK(strcmp(I18N_CHINESE_STRINGS[i - 1].english, I18N_CHINESE_STRINGS[i].english) < 0);
    for (size_t i = 0; i < I18N_STRING_COUNT; i++) OK(tr(I18N_STRINGS[i].english) != I18N_STRINGS[i].english);
    for (size_t i = 0; i < I18N_CHINESE_COUNT; i++) {
        OK(same_specifiers(I18N_CHINESE_STRINGS[i].english, I18N_CHINESE_STRINGS[i].chinese));
        OK(drawable(I18N_CHINESE_STRINGS[i].chinese));
    }
    for (int i = 0; i < 12; i++) {
        i18n_format_month_day(i, 1, 2026, date, sizeof(date));
        OK(drawable(date) && drawable(i18n_weekday(i)));
    }
    i18n_set_language(I18N_EN);
    i18n_lang_t language = I18N_NL;
    OK(web_form_language("action=language&language=pt-BR", &language) && language == I18N_PT_BR);
    OK(web_form_language("language=en", &language) && language == I18N_EN);
    OK(!web_form_language("language=xx", &language) && !web_form_language("language=", &language) &&
       !web_form_language("language=fr-CA", &language) && !web_form_language("action=language", &language) && language == I18N_EN);
    OK(web_form_pages("page1=3&page2=2&page3=1&page4=0", &order) && order.page[0] == 3 && order.page[3] == 0);
    OK(!web_form_pages("page1=1&page2=1&page3=2&page4=0", &order) && !web_form_pages("page1=1&page2=0&page3=2", &order));
    OK(!web_form_pages("page1=1&page2=0&page3=2&page4=4", &order) && !web_form_pages("page1=1&page2=0&page3=2&page4=", &order));
    OK(order.page[0] == 3); // left alone

    static web_networks_t near;
    char ssid[WEB_SSID_MAX + 1];
    web_networks_add(&near, "Home");
    web_networks_add(&near, "");
    web_networks_add(&near, "Home");
    web_networks_add(&near, "A&B");
    OK(near.count == 2 && web_networks_has(&near, "A&B") && !web_networks_has(&near, "home"));
    web_form_network("network=A%26B&ssid=&password=x", ssid);
    OK(strcmp(ssid, "A&B") == 0);
    web_form_network("network=Home&ssid=Other+one", ssid);
    OK(strcmp(ssid, "Other one") == 0);
    web_form_network("network=Home&ssid=123456789012345678901234567890123", ssid); // 33: too long
    OK(ssid[0] == '\0');
    web_form_network("network=&ssid=", ssid);
    OK(ssid[0] == '\0');
    const page_order_t default_order = page_order_default();
    web_page_t picked = {.setup_part = {write_pages, &default_order}, .signed_in = true, .setup = WEB_SETUP_ASK, .address = "192.168.71.1", .networks = &near, .ssid = "A&B",
                         .password = "", .device_eui = "", .api_id = "", .api_key = ""};
    OK(web_page_render(&picked, html, sizeof(html)) > 0 && strstr(html, "<option value=\"A&amp;B\" selected>") != NULL);
    OK(strstr(html, "name=rescan") != NULL && strstr(html, "name=page4") != NULL && strstr(html, "name=ssid value=\"\"") != NULL);
    picked.ssid = "Hidden";
    OK(web_page_render(&picked, html, sizeof(html)) > 0 && strstr(html, "name=ssid value=\"Hidden\"") != NULL);
    for (int i = 0; i < 30; i++) { // the largest page: every name full of characters that grow when escaped
        char name[WEB_SSID_MAX + 1];
        snprintf(name, sizeof(name), "%02d\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"", i);
        web_networks_add(&near, name);
    }
    OK(near.count == WEB_NETWORKS_MAX && web_page_render(&picked, html, sizeof(html)) > 0);

    const web_page_t setup = {.setup_part = {write_pages, &default_order}, .signed_in = true, .setup = WEB_SETUP_ASK, .address = "192.168.71.1", .ssid = "Caf\"", .password = "se<cret",
                              .device_eui = "2CF7F1C0AABBCCDD", .api_id = "ID", .api_key = "KEY1"};
    OK(web_page_render(&setup, html, sizeof(html)) > 0 && strstr(html, "value=setup") != NULL && strstr(html, "se&lt;cret") != NULL);
    OK(strstr(html, "name=api_key") != NULL && strstr(html, "https://") == NULL && strstr(html, "http-equiv=refresh") == NULL);
    web_page_t other = setup;
    other.setup = WEB_SETUP_WORKING;
    OK(web_page_render(&other, html, sizeof(html)) > 0 && strstr(html, "http-equiv=refresh") != NULL && strstr(html, "KEY1") == NULL);
    other.signed_in = false;
    other.setup = WEB_SETUP_ASK;
    OK(web_page_render(&other, html, sizeof(html)) > 0 && strstr(html, "name=pin") != NULL && strstr(html, "2CF7F1C0") == NULL);
    own_settings_t own = {.settings = s, .profile = &RETERMINAL_PROFILE};
    web_page_t page = {.address = "192.0.2.7", .device_eui = "2CF7F1C0AABBCCDD", .api_id = "ID\"1", .ssid = "<script>\"'&", .settings = {write_settings, &own}};
    OK(web_page_render(&page, html, sizeof html) == strlen(html));
    OK(strstr(html, "/licenses.txt") != NULL);
    OK(strstr(html, "name=pin") != NULL && strstr(html, "name=model") == NULL && strstr(html, "name=ssid") == NULL);
    page.signed_in = true;
    OK(web_page_render(&page, html, sizeof html) > 0);
    OK(strstr(html, "name=model") != NULL && strstr(html, "name=ssid") == NULL && strstr(html, "https://192.0.2.7/") != NULL);
    OK(strstr(html, "name=eui") == NULL && strstr(html, "2CF7F1C0") == NULL); // only over HTTPS
    page.secure = true;
    OK(web_page_render(&page, html, sizeof html) > 0);
    OK(strstr(html, "value=\"&lt;script&gt;&quot;&#39;&amp;\"") != NULL && strstr(html, "<script") == NULL);
    OK(strstr(html, "name=always_on") == NULL); // the reTerminal can tell when it's plugged in
    OK(strstr(html, "for about 30 seconds") != NULL);
    own.profile = &XIAO75_PROFILE;
    OK(web_page_render(&page, html, sizeof html) > 0);
    OK(strstr(html, "name=always_on") != NULL && strstr(html, "for a few seconds") != NULL);
    OK(strstr(html, "<option value=\"4097\" selected>") != NULL);
    OK(strstr(html, "2CF7F1C0AABBCCDD") != NULL && strstr(html, "ID&quot;1") != NULL);
    OK(web_page_render(&page, html, 500) == 0);
    own.profile = &XIAO29_PROFILE; // no charts, no choice of pages and no battery
    OK(web_page_render(&page, html, sizeof html) > 0 && strstr(html, "name=refresh_usb") != NULL && strstr(html, "name=model") != NULL);
    OK(strstr(html, "name=chart1") == NULL && strstr(html, "name=page1") == NULL && strstr(html, "name=refresh_battery") == NULL);
    OK(strstr(html, "name=always_on") == NULL);
}

// What each device says about itself: complete, translated and short enough.
static void test_profiles(void)
{
    static const board_profile_t *const PROFILES[] = {&RETERMINAL_PROFILE, &XIAO75_PROFILE, &XIAO29_PROFILE};
    for (int i = 0; i < 3; i++) {
        const board_profile_t *p = PROFILES[i];
        const char *const texts[] = {p->set_up, p->no_connection, p->charge, p->web_off, p->refresh};
        OK(p->user_agent[0] != '\0' && strlen(p->network_name) + 6 < 32); // a network's name is at most 32
        OK(p->width % 8 == 0 && p->width * p->height / 2 <= GFX_BYTES && (p->inks == 2 || p->inks == 4 || p->inks == 6));
        OK(board_profile_small(p) == (p == &XIAO29_PROFILE));
        int credits = 0;
        while (p->screen_credits[credits] != NULL) credits++;
        OK(credits >= 1 && credits <= 2);
        for (int text = 0; text < 5; text++) {
            if (!p->battery && (texts[text] == p->charge || texts[text] == p->web_off)) {
                OK(texts[text] == NULL); // never shown
                continue;
            }
            for (int language = 1; language < I18N_LANG_COUNT; language++) {
                i18n_set_language((i18n_lang_t)language);
                OK(strcmp(tr(texts[text]), texts[text]) != 0); // it has a translation
            }
        }
    }
    i18n_set_language(I18N_EN);
}

// Runs every test. Takes no arguments. Returns: 0 if all passed, else 1.
int main(void)
{
    test_iso_time();
    test_forecast();
    test_alerts();
    test_schedule();
    test_prefs();
    test_snapshot();
    test_gfx();
    test_small_gfx();
    test_tiles();
    test_device();
    test_charts();
    test_web();
    test_profiles();
    printf("snapshot_t: %zu of %d bytes\n", sizeof(snapshot_t), SNAPSHOT_MAX_BYTES);
    printf(s_failures ? "%d FAILED\n" : "all passed\n", s_failures);
    return s_failures != 0;
}
