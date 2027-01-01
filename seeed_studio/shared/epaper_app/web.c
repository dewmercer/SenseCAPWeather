// seeed_studio/shared/epaper_app/web.c
// Purpose:
//   Implementation of web.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "web.h"

#include <stdio.h>
#include <string.h>

#include "format/i18n.h"
#include "format/unit_preferences.h"
#include "model/settings_form.h"
#include "model/web_form.h"
#include "net/web_server.h"
#include "storage/settings.h"
#include "ui/gfx.h"
#include "ui/settings_html.h"

// The device; set by web_init().
static const board_t *s_board;
// The page order last chosen on the setup page, right or wrong, and whether one
// was. Not written once it has been accepted for trying.
static page_order_t s_typed;
static bool s_typed_any;

// Reads the current settings. out: receives them. Returns: nothing (void).
static void load(web_settings_t *out)
{
    memset(out, 0, sizeof(*out));
    out->units = unit_preferences_get();
    settings_forecast_model(out->model, sizeof(out->model));
    settings_charts(&out->charts);
    settings_refresh(&out->refresh);
    settings_page_order(&out->pages);
    out->always_on = settings_always_on();
}

// Writes the settings' fields; see html_part_t. page: the page. context: unused. Returns: nothing (void).
static void write_settings(html_t *page, const void *context)
{
    (void)context;
    web_settings_t settings;
    load(&settings);
    settings_html_write(page, &settings, s_board->profile);
}

// Saves them; see web_app_t's save_settings. body, changes, outcome: as there. Returns: true if saved.
static bool save_settings(const char *body, unsigned *changes, const char **outcome)
{
    web_settings_t before, after;
    load(&before);
    after = before;
    if (!web_form_settings(body, &after)) {
        *outcome = tr("Choose at least one chart.");
        return false;
    }
    if (!board_profile_small(s_board->profile) && !web_form_pages(body, &after.pages)) {
        *outcome = tr("Choose each page once.");
        return false;
    }
    const bool data = strcmp(before.model, after.model) != 0 || memcmp(&before.charts, &after.charts, sizeof(after.charts)) != 0;
    *changes = data ? WEB_CHANGED_DATA : WEB_CHANGED_DISPLAY;
    unit_preferences_set(&after.units);
    return settings_save_forecast_model(after.model) == ESP_OK && settings_save_charts(&after.charts) == ESP_OK &&
           settings_save_refresh(&after.refresh) == ESP_OK && settings_save_page_order(&after.pages) == ESP_OK &&
           settings_save_always_on(after.always_on) == ESP_OK;
}

// Writes the setup page's page order; see html_part_t. page, context: as for write_settings(). Returns: nothing (void).
static void write_setup(html_t *page, const void *context)
{
    (void)context;
    page_order_t order = s_typed;
    if (!s_typed_any) settings_page_order(&order);
    settings_html_write_pages(page, &order);
}

// Reads it; see web_app_t's read_setup. body: as there. Returns: NULL or the translated problem.
static const char *read_setup(const char *body)
{
    page_order_t valid;
    for (int i = 0; i < PAGE_ORDER_COUNT; i++) {
        char key[8], value[2];
        snprintf(key, sizeof(key), "page%d", i + 1);
        web_form_value(body, key, value, sizeof(value));
        s_typed.page[i] = (uint8_t)(value[0] - '0');
    }
    s_typed_any = true;
    return web_form_pages(body, &valid) ? NULL : tr("Choose each page once.");
}

// See web.h.
void web_init(const board_t *board)
{
    static web_app_t app = {.settings = {.write = write_settings}, .save_settings = save_settings,
                            .setup = {.write = write_setup}, .read_setup = read_setup};
    s_board = board;
    app.licenses = board->licenses;
    if (board_profile_small(board->profile)) { // its pages have a fixed order
        app.setup.write = NULL;
        app.read_setup = NULL;
    }
    web_server_init(&app);
}

// See web.h.
void web_set_picture(const uint8_t *picture)
{
    static uint8_t header[GFX_BMP_HEADER];
    gfx_bmp_header(header, s_board->profile->inks);
    web_server_set_screen(header, sizeof(header), picture, gfx_bytes());
}

// See web.h.
esp_err_t web_save_setup(void)
{
    return board_profile_small(s_board->profile) ? ESP_OK : settings_save_page_order(&s_typed);
}
