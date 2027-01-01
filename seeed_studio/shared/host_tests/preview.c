// seeed_studio/shared/host_tests/preview.c
// Purpose:
//   Draws every page with made-up data and writes it as a picture, to check the layout without a device.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "format/i18n.h"
#include "format/iso_time.h"
#include "format/unit_preferences.h"
#include "ui/gfx.h"
#include "ui/pages.h"
#include "ui/settings_html.h"
#include "ui/web_page.h"
#include "reterminal/main/profile.h"
#include "xiao29/main/profile.h"
#include "xiao75/main/profile.h"

// The moment every preview pretends it is: 2026-12-26 14:40 in Seattle.
#define NOW ((time_t)1798324800)
// Seattle's offset in winter, seconds.
#define OFFSET (-8 * 3600)

// The picture, big enough for any screen.
static uint8_t s_picture[GFX_BYTES];
// Where pictures go; set from the command line.
static const char *s_directory;
// The device whose pages are drawn; set from the command line.
static const board_profile_t *s_profile;

// Writes the picture as a PPM file in roughly the colours the panel shows.
// name: file name without its extension. Returns: nothing.
static void save(const char *name)
{
    static const uint8_t RGB[7][3] = {{0, 0, 0}, {245, 245, 240}, {230, 200, 40}, {196, 50, 58}, {255, 0, 255}, {40, 85, 180}, {60, 140, 75}};
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.ppm", s_directory, name);
    FILE *f = fopen(path, "wb");
    if (f == NULL) { perror(path); return; }
    fprintf(f, "P6 %d %d 255\n", gfx_width(), gfx_height());
    for (int y = 0; y < gfx_height(); y++) {
        for (int x = 0; x < gfx_width(); x++) {
            fwrite(RGB[gfx_ink_shown(gfx_get(x, y), s_profile->inks)], 1, 3, f);
        }
    }
    fclose(f);
}

// Adds a tile. low/high and from/to: range and trend, left out when both are equal.
static void add(snapshot_t *s, const char *id, const char *unit, double value, double low, double high, double from, double to)
{
    snapshot_tile_t *t = &s->tiles[s->tile_count++];
    snprintf(t->id, sizeof(t->id), "%s", id);
    snprintf(t->unit, sizeof(t->unit), "%s", unit);
    t->value = (float)value;
    t->low = (float)low;
    t->high = (float)high;
    t->trend_from = (float)from;
    t->trend_to = (float)to;
    t->flags = (uint8_t)((low < high ? SNAPSHOT_TILE_HAS_RANGE : 0) | (from < to || from > to ? SNAPSHOT_TILE_HAS_TREND : 0));
}

// Fills in a normal winter day. s: overwritten. Returns: nothing.
static void typical(snapshot_t *s)
{
    memset(s, 0, sizeof(*s));
    s->magic = SNAPSHOT_MAGIC;
    s->updated = NOW;
    s->reading_time = NOW - 240;
    s->utc_offset_s = OFFSET;
    s->has_position = true;
    s->latitude = 47.6062;
    s->longitude = -122.3321;
    s->has_status = true;
    s->status = (sensecap_station_status_t){.online = true, .battery_percent = 90, .report_interval_minutes = 5};
    add(s, "4097", "\xC2\xB0" "C", 7.3, 2.8, 8.9, 6.6, 7.3);
    add(s, "4113", "mm", 0.6, 0, 2.2, 0, 0);
    add(s, "4105", "m/s", 5.8, 0, 9.4, 0, 0);
    add(s, "4213", "mm", 11.4, 0, 0, 0, 0);
    add(s, "4191", "m/s", 11.2, 0.4, 14.9, 0, 0);
    add(s, "4098", "%", 86, 71, 95, 91, 86);
    add(s, "4101", "Pa", 100820, 100610, 101490, 100990, 100820);
    add(s, "4104", "\xC2\xB0", 225, 0, 0, 0, 0);
    add(s, "4099", "Lux", 8450, 0, 23110, 0, 0);
    add(s, "4190", "", 0.4, 0, 1.2, 0, 0);
    add(s, "air_quality", "", 42, 18, 57, 0, 0);
    add(s, "indoor_temp", "\xC2\xB0" "C", 21.4, 0, 0, 0, 0);
    add(s, "indoor_humidity", "%", 41, 0, 0, 0, 0);

    s->chart_end = NOW - 240;
    s->charts = charts_default();
    static sensecap_history_point_t p[4][288], direction[288];
    for (int i = 0; i < 288; i++) {
        double h = i / 12.0;
        time_t t = (time_t)s->chart_end - (287 - i) * 300;
        double wind = fabs(4 + 3 * sin(h / 2.1) + 1.2 * sin(h * 5));
        p[0][i] = (sensecap_history_point_t){t, 6 - 3 * cos((h - 0) * 3.14159265358979 / 12) + 0.2 * sin(h * 7)};
        p[1][i] = (sensecap_history_point_t){t, 101490 - 30 * h + 60 * sin(h / 3)};
        p[2][i] = (sensecap_history_point_t){t, h < 6 ? 2 : h < 15 ? 2 + (h - 6) * 1.4 : 14.6 - (h - 15) * 0.35};
        p[3][i] = (sensecap_history_point_t){t, wind};
        direction[i] = (sensecap_history_point_t){t, fmod(200 + 50 * sin(h / 4) + 720, 360)};
        wind_rose_add(&s->rose, direction[i].value + 25 * sin(h * 9), i % 17 == 0 ? 0.2 : wind);
    }
    snapshot_series_build(p[0], 288, (time_t)s->chart_end, &s->series[0]);
    snapshot_series_build(p[1], 288, (time_t)s->chart_end, &s->series[1]);
    snapshot_series_build(p[2], 288, (time_t)s->chart_end, &s->series[2]);
    snapshot_series_build(p[3], 288, (time_t)s->chart_end, &s->series[3]);
    snapshot_arrows_build(direction, 288, p[3], 288, (time_t)s->chart_end, s);

    forecast_t *f = &s->forecast;
    f->source = FORECAST_SOURCE_NWS;
    static const uint8_t HOUR_ICONS[] = {FORECAST_ICON_RAIN, FORECAST_ICON_CLOUD, FORECAST_ICON_CLOUD_MOON, FORECAST_ICON_MOON,
                                         FORECAST_ICON_FOG, FORECAST_ICON_STORM, FORECAST_ICON_CLOUD_SUN, FORECAST_ICON_SUN};
    static const uint8_t DAY_ICONS[] = {FORECAST_ICON_RAIN, FORECAST_ICON_SNOW, FORECAST_ICON_CLOUD_SUN, FORECAST_ICON_SUN,
                                        FORECAST_ICON_STORM, FORECAST_ICON_FOG, FORECAST_ICON_CLOUD};
    for (int i = 0; i < FORECAST_HOURS; i++) {
        f->hours[f->hour_count++] = (forecast_hour_t){.time = NOW - 2400 + i * 10800, .temp_f = (int16_t)(45 - i), .pop = (int16_t)(80 - 11 * i),
                                                      .wind_mph = (int16_t)(12 + i), .icon = HOUR_ICONS[i], .wind_dir = "SSW"};
    }
    for (int i = 0; i < FORECAST_DAYS; i++) {
        f->days[f->day_count++] = (forecast_day_t){.day = iso_time_days(2026, 12, 26) + i, .high_f = (int16_t)(47 - i), .low_f = (int16_t)(38 - 2 * i),
                                                   .wind_mph = 15, .icon = DAY_ICONS[i], .wind_dir = "SW"};
    }
    const int32_t today = iso_time_days(2026, 12, 26);
    s->records = (station_records_t){.high = {true, 34.6, today - 130}, .low = {true, -3.9, today - 9}, .gust = {true, 21.7, today - 40},
                                     .wettest = {true, 48.3, today - 22}, .since_day = today - 150, .day_count = 120,
                                     .month_heating = 312.4, .month_cooling = 0};
}

// Draws and saves every page. name: prefix. Returns: nothing.
static void draw_all(const char *name, const snapshot_t *s, const page_context_t *c)
{
    static const char *const PAGES[] = {"1-dashboard", "2-forecast", "3-charts", "4-station", "5-about"};
    for (int i = 0; i < PAGE_COUNT; i++) {
        if (i == PAGE_CHARTS && board_profile_small(s_profile)) continue; // it has none
        char file[64];
        snprintf(file, sizeof(file), "%s-%s", name, PAGES[i]);
        page_context_t context = *c;
        context.position = i;
        pages_draw((page_t)i, s, &context);
        save(file);
    }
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

// Writes the web settings page, signed in and not, over HTTPS and HTTP.
// language: the current one, for the file names. Returns: nothing.
static void save_web(i18n_lang_t language)
{
    static char html[WEB_PAGE_MAX];
    for (int i = 0; i < 3; i++) {
        const own_settings_t own = {.profile = s_profile, .settings = {.units = unit_preferences_get(), .charts = charts_default(), .refresh = {SCHEDULE_BATTERY_DEFAULT_MIN, SCHEDULE_USB_DEFAULT_MIN}, .pages = page_order_default()}};
        const web_page_t page = {.signed_in = i > 0, .secure = i > 1, .address = "192.168.100.100", .error = i == 0,
                                 .message = i == 0 ? tr("Wrong PIN.") : i == 1 ? tr("Saved. The device's screen will update in a minute or two.") : NULL,
                                 .device_eui = "2CF7F1C0EXAMPLE0", .api_id = "EXAMPLEAPPID", .ssid = "Caf\xC3\xA9 <\"&'>", .settings = {write_settings, &own}, .picture = true};
        size_t length = web_page_render(&page, html, sizeof(html));
        char path[512];
        snprintf(path, sizeof(path), "%s/web-%s-%d.html", s_directory, i18n_lang_tag(language), i);
        FILE *f = fopen(path, "wb");
        if (f == NULL) { perror(path); return; }
        fwrite(html, 1, length, f);
        fclose(f);
        if (i > 0) printf("%s: %zu bytes\n", i18n_lang_tag(language), length);
    }
}

// argv[1]: an existing directory for the pictures. argv[2]: the device,
// "reterminal", "xiao75" or "xiao29". Returns: 0, 1 on failure, or 2 without both.
int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    s_directory = argv[1];
    if (strcmp(argv[2], "reterminal") == 0) s_profile = &RETERMINAL_PROFILE;
    if (strcmp(argv[2], "xiao75") == 0) s_profile = &XIAO75_PROFILE;
    if (strcmp(argv[2], "xiao29") == 0) s_profile = &XIAO29_PROFILE;
    if (s_profile == NULL) return 2;
    gfx_set_target(s_picture, s_profile->width, s_profile->height);
    unit_preferences_init();
    static snapshot_t s;
    page_context_t c = {.profile = s_profile, .now = NOW, .battery_percent = s_profile->battery ? 76 : -1, .usb = !s_profile->battery, .version = "1.4.0", .address = "", .pin = "4821"};

    typical(&s);
    draw_all("typical", &s, &c);
    // The last of those the way the web page offers it.
    char path[512];
    uint8_t header[GFX_BMP_HEADER];
    snprintf(path, sizeof(path), "%s/screen.bmp", s_directory);
    FILE *bmp = fopen(path, "wb");
    if (bmp == NULL) { perror(path); return 1; }
    gfx_bmp_header(header, s_profile->inks);
    fwrite(header, 1, sizeof(header), bmp);
    fwrite(s_picture, 1, gfx_bytes(), bmp);
    fclose(bmp);

    // The Charts page with one to three charts, wind among them.
    static const uint8_t ORDER[] = {CHART_WIND, CHART_PRESSURE, CHART_TEMPERATURE};
    const snapshot_series_t series[] = {s.series[3], s.series[1], s.series[0]};
    for (int count = 1; count <= 3 && !board_profile_small(s_profile); count++) {
        char file[32];
        s.charts.count = (uint8_t)count;
        memcpy(s.charts.kind, ORDER, (size_t)count);
        memcpy(s.series, series, (size_t)count * sizeof(series[0]));
        snprintf(file, sizeof(file), "charts-%d", count);
        pages_draw(PAGE_CHARTS, &s, &c);
        save(file);
    }
    typical(&s);

    // Long German text, metric units, alerts, station trouble and a named model.
    i18n_set_language(I18N_DE);
    unit_preferences_t metric = {UNIT_TEMPERATURE_CELSIUS, UNIT_PRESSURE_HPA, UNIT_SPEED_KPH, UNIT_RAIN_MM};
    unit_preferences_set(&metric);
    s.alerts = (nws_alerts_t){.shown = 3, .total = 5, .items = {{"High Wind Warning", NWS_SEVERITY_SEVERE, NOW + 30000},
                              {"Winter Weather Advisory", NWS_SEVERITY_MODERATE, NOW + 90000}, {"Flood Watch", NWS_SEVERITY_MODERATE, 0}}};
    s.status.battery_low = true;
    s.status.battery_percent = 12;
    s.forecast.source = FORECAST_SOURCE_OPEN_METEO;
    strcpy(s.forecast.model, "meteofrance_seamless");
    c.wind_arrows = WIND_ARROWS_TO;
    c.usb = true;
    draw_all("german", &s, &c);
    // The same in Chinese, which has its own font and line breaks, with the web page on.
    i18n_set_language(I18N_ZH);
    c.address = "192.168.100.100";
    draw_all("chinese", &s, &c);
    c.address = "";
    c.usb = !s_profile->battery;

    // Summer in the Far North in French: three-digit figures, sun up all day.
    i18n_set_language(I18N_FR);
    unit_preferences_t odd = {UNIT_TEMPERATURE_FAHRENHEIT, UNIT_PRESSURE_MMHG, UNIT_SPEED_SMOOTS_PER_FORTNIGHT, UNIT_RAIN_SMOOTS};
    unit_preferences_set(&odd);
    typical(&s);
    s.tiles[0].value = 40.3f;
    s.tiles[0].high = 41.2f;
    s.latitude = 78.2;
    s.failures = 3;
    s.updated = NOW - 100000;
    s.reading_time = NOW - 100000;
    draw_all("extreme", &s, &c);

    // Nothing but a temperature: new station, no position, no history.
    i18n_set_language(I18N_EN);
    unit_preferences_t us = {UNIT_TEMPERATURE_FAHRENHEIT, UNIT_PRESSURE_INHG, UNIT_SPEED_KNOTS, UNIT_RAIN_MM};
    unit_preferences_set(&us);
    memset(&s, 0, sizeof(s));
    add(&s, "4097", "\xC2\xB0" "C", -23.4, 0, 0, 0, 0);
    s.reading_time = NOW;
    if (s_profile->battery) c.battery_percent = 9;
    draw_all("sparse", &s, &c);
    s.tile_count = 0;
    s.reading_time = 0;
    pages_draw(PAGE_DASHBOARD, &s, &c);
    save("empty-1-dashboard");

    // The About page is mostly text, so check that it fits in every language.
    for (int language = 0; language < I18N_LANG_COUNT; language++) {
        char file[32];
        i18n_set_language((i18n_lang_t)language);
        snprintf(file, sizeof(file), "about-%s", i18n_lang_tag((i18n_lang_t)language));
        c.position = PAGE_ABOUT;
        c.address = language % 2 ? "192.168.100.100" : "";
        c.web_until = language == I18N_DE + 1 || language == I18N_FR ? NOW + 600 : 0;
        c.pin = language == I18N_NL ? "" : "4821";
        pages_draw(PAGE_ABOUT, &s, &c);
        save(file);
        save_web((i18n_lang_t)language);
    }

    // The setup screen and its web page, in every language.
    for (int language = 0; language < I18N_LANG_COUNT; language++) {
        char file[32], network[40];
        static char html[WEB_PAGE_MAX];
        const char *const tag = i18n_lang_tag((i18n_lang_t)language);
        i18n_set_language((i18n_lang_t)language);
        snprintf(network, sizeof(network), "%sA1B2C3", s_profile->network_name);
        pages_draw_setup(&(setup_context_t){.heading = s_profile->set_up, .network = network, .password = "abcdefghjk", .address = "192.168.71.1",
                                            .pin = "4821", .device = "reTerminal E1002 (A1B2C3)"});
        snprintf(file, sizeof(file), "setup-%s", tag);
        save(file);
        const web_networks_t networks = {.count = 3, .name = {"Home", "Caf\xC3\xA9 <\"&'>", "Neighbours 2.4"}};
        const page_order_t order = page_order_default();
        const web_page_t page = {.signed_in = true, .setup = WEB_SETUP_ASK, .address = "192.168.71.1", .networks = &networks, .ssid = "", .password = "",
                                 .device_eui = "", .api_id = "", .api_key = "", .setup_part = {write_pages, &order}};
        const size_t length = web_page_render(&page, html, sizeof(html));
        snprintf(path, sizeof(path), "%s/web-setup-%s.html", s_directory, tag);
        FILE *f = fopen(path, "wb");
        if (f == NULL) { perror(path); return 1; }
        fwrite(html, 1, length, f);
        fclose(f);
    }

    char text[256];
    i18n_set_language(I18N_FR);
    snprintf(text, sizeof(text), tr("In the SenseCAP Weather app on your phone, choose Add SenseCAP Indicator or ePaper Display, then pick %s."), "reTerminal E1002 (A1B2C3)");
    pages_draw_notice(tr("Set Up reTerminal E1002"), text);
    save("notice-setup");
    for (int language = 0; language < I18N_LANG_COUNT; language++) {
        char file[40];
        i18n_set_language((i18n_lang_t)language);
        pages_draw_notice(tr("No Connection"), tr(s_profile->no_connection));
        snprintf(file, sizeof(file), "notice-connection-%s", i18n_lang_tag((i18n_lang_t)language));
        save(file);
    }
    return 0;
}
