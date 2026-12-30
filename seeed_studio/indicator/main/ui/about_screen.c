// seeed_studio/indicator/main/ui/about_screen.c
// Purpose:
//   Implementation of ui/about_screen.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "ui/about_screen.h"

#include <stdio.h>

#include "esp_app_desc.h"
#include "fonts/sensecap_fonts.h"
#include "format/i18n.h"
#include "lvgl.h"
#include "net/wifi.h"
#include "storage/web_access.h"
#include "ui/qr_view.h"

// Where the source code is.
#define SOURCE_URL "github.com/dewmercer/SenseCAPWeather"
// Width and height of the QR code with its margin, pixels.
#define QR_SIZE 160
// How often the address is checked, ms.
#define UPDATE_MS 1000
// How long the page keeps the idle screen away, so there's time to scan the
// code and type the PIN, in units of UPDATE_MS: 3 minutes.
#define AWAKE_UPDATES 180

// The services this device uses, each with what for (English, translated when
// shown). Keep in step with the other platforms' About pages. Open-Meteo's
// CC BY 4.0 licence requires its credit.
static const char *const SERVICES[][2] = {
    {"SenseCAP (sensecap.seeed.cc)", "Station readings and history"},
    {"Open-Meteo.com (CC BY 4.0)", "Air Quality"},
};

// This page, or NULL while it isn't showing, and the screen to go back to.
static lv_obj_t *s_screen, *s_previous_screen;
// The QR code, and the text beside it. Valid while s_screen is.
static lv_obj_t *s_qr, *s_address_label;
// The address shown, in network byte order; 0 for none.
static uint32_t s_address;
// Runs update_cb() while the page is showing.
static lv_timer_t *s_timer;
// Updates left before the idle screen may appear. Valid range: 0 to AWAKE_UPDATES.
static int s_awake;

// Shows the web page's address, or that there's no connection. Takes no
// arguments. Returns: nothing (void).
static void show_address(void)
{
    char address[16], url[32], pin[WEB_PIN_DIGITS + 1] = "";
    bool own = false;
    s_address = wifi_address();
    if (s_address == 0) {
        lv_obj_add_flag(s_qr, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(s_address_label, tr("No Connection"));
        return;
    }
    wifi_address_text(s_address, address);
    snprintf(url, sizeof(url), "http://%s/", address); // not HTTPS, as phones balk at the device's own certificate
    qr_view_set(s_qr, url);
    lv_obj_clear_flag(s_qr, LV_OBJ_FLAG_HIDDEN);
    web_access_pin(pin, &own);
    // A PIN the user chose may be one they use elsewhere.
    if (own) lv_label_set_text_fmt(s_address_label, "%s\n\n%s", url, tr("PIN: the one you set"));
    else lv_label_set_text_fmt(s_address_label, "%s\n\nPIN: %s", url, pin);
}

// Timer callback: follows a change of address, and keeps the idle screen away
// for a while. timer: unused. Returns: nothing (void).
static void update_cb(lv_timer_t *timer)
{
    (void)timer;
    if (wifi_address() != s_address) show_address();
    if (s_awake > 0) {
        s_awake--;
        lv_disp_trig_activity(NULL);
    }
}

// Click handler of the Back button: returns to the previous screen.
// e: unused. Returns: nothing (void).
static void back_btn_cb(lv_event_t *e)
{
    (void)e;
    lv_timer_del(s_timer);
    lv_scr_load(s_previous_screen);
    lv_obj_del_async(s_screen); // not now, as this event is still being handled
    s_screen = NULL;
}

// Adds a line of text, wrapped to its container's width. parent: the container.
// font: its font. text: already translated. Returns: the label.
static lv_obj_t *add_text(lv_obj_t *parent, const lv_font_t *font, const char *text)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_width(label, lv_pct(100));
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(label, font, 0);
    lv_label_set_text(label, text);
    return label;
}

// Makes a row that's only there for layout. align: how to spread what's in it. Returns: the row.
static lv_obj_t *add_row(lv_flex_align_t align)
{
    lv_obj_t *row = lv_obj_create(s_screen);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, align, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 14, 0);
    return row;
}

// See about_screen.h.
void about_screen_show(void)
{
    char text[96];
    s_previous_screen = lv_scr_act();
    s_screen = lv_obj_create(NULL);
    lv_obj_set_flex_flow(s_screen, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(s_screen, 14, 0);
    lv_obj_set_style_pad_row(s_screen, 8, 0);

    lv_obj_t *header = add_row(LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_t *back = lv_btn_create(header);
    lv_obj_add_event_cb(back, back_btn_cb, LV_EVENT_CLICKED, NULL);
    lv_label_set_text_fmt(lv_label_create(back), LV_SYMBOL_LEFT " %s", tr("Back"));
    lv_label_set_text(lv_label_create(header), tr("About"));
    lv_obj_set_style_text_font(header, &sensecap_latin_14, 0); // for both

    add_text(s_screen, &sensecap_latin_24, "SenseCAP Weather");
    snprintf(text, sizeof(text), tr("Version %s"), esp_app_get_description()->version);
    add_text(s_screen, &sensecap_latin_14, text);
    add_text(s_screen, &sensecap_latin_14, "Copyright \xC2\xA9 2026 David Mercer\n" SOURCE_URL);

    add_text(s_screen, &sensecap_latin_24, tr("Settings in a Web Browser"));
    lv_obj_t *web = add_row(LV_FLEX_ALIGN_START);
    s_qr = qr_view_create(web, QR_SIZE, "");
    s_address_label = add_text(web, &sensecap_latin_14, "");
    lv_obj_set_flex_grow(s_address_label, 1);
    show_address();

    add_text(s_screen, &sensecap_latin_24, tr("Data Sources"));
    for (size_t i = 0; i < sizeof(SERVICES) / sizeof(SERVICES[0]); i++) {
        snprintf(text, sizeof(text), "%s: %s", SERVICES[i][0], tr(SERVICES[i][1]));
        add_text(s_screen, &sensecap_latin_14, text);
    }
    add_text(s_screen, &sensecap_latin_14,
             tr("SenseCAP Weather firmware is free for noncommercial use under the PolyForm Noncommercial License 1.0.0. "
                "Commercial use needs a separate agreement."));

    s_awake = AWAKE_UPDATES;
    s_timer = lv_timer_create(update_cb, UPDATE_MS, NULL);
    lv_scr_load(s_screen);
}
