// seeed_studio/indicator/main/ui/setup_again_screen.c
// Purpose:
//   Implementation of ui/setup_again_screen.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "ui/setup_again_screen.h"

#include "lvgl.h"
#include "esp_log.h"
#include "esp_system.h"
#include "fonts/sensecap_fonts.h"
#include "format/i18n.h"
#include "net/wifi_link.h"
#include "storage/credentials_store.h"

// ESP_LOG tag for this file.
static const char *TAG = "setup_again";

// This page, or NULL while it isn't showing.
static lv_obj_t *s_screen = NULL;
// The screen to go back to. Set by setup_again_screen_show().
static lv_obj_t *s_previous_screen = NULL;

// Click handler of the Back button: returns to the previous screen.
// e: unused. Returns: nothing (void).
static void back_btn_cb(lv_event_t *e)
{
    (void)e;
    lv_scr_load(s_previous_screen);
    lv_obj_del_async(s_screen); // not now, as this event is still being handled
    s_screen = NULL;
}

// Click handler of the Erase and Restart button. Either erasure alone is
// enough for the device to start in setup. e: unused. Doesn't return.
static void erase_btn_cb(lv_event_t *e)
{
    (void)e;
    esp_err_t err = wifi_link_forget();
    if (err != ESP_OK) ESP_LOGE(TAG, "erasing the Wi-Fi network: %s", esp_err_to_name(err));
    err = credentials_store_clear();
    if (err != ESP_OK) ESP_LOGE(TAG, "erasing the SenseCAP details: %s", esp_err_to_name(err));
    esp_restart();
}

// Adds a wide button. text: its label, already translated. on_click: its handler.
// Returns: the button.
static lv_obj_t *add_button(const char *text, lv_event_cb_t on_click)
{
    lv_obj_t *button = lv_btn_create(s_screen);
    lv_obj_set_size(button, 320, 60);
    lv_obj_add_event_cb(button, on_click, LV_EVENT_CLICKED, NULL);
    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, text);
    lv_obj_center(label);
    return button;
}

// See setup_again_screen.h.
void setup_again_screen_show(void)
{
    s_previous_screen = lv_scr_act();
    s_screen = lv_obj_create(NULL);
    lv_obj_set_flex_flow(s_screen, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(s_screen, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(s_screen, 16, 0);

    lv_obj_t *title = lv_label_create(s_screen);
    lv_label_set_text(title, tr("Set Up Again"));
    lv_obj_set_style_text_font(title, &sensecap_latin_24, 0);

    lv_obj_t *text = lv_label_create(s_screen);
    lv_obj_set_width(text, lv_pct(80));
    lv_label_set_long_mode(text, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(text, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(text, tr("This erases the saved Wi-Fi network and SenseCAP details, then restarts the device for setup."));

    add_button(tr("Back"), back_btn_cb);
    lv_obj_set_style_bg_color(add_button(tr("Erase and Restart"), erase_btn_cb), lv_palette_main(LV_PALETTE_RED), 0);
    lv_scr_load(s_screen);
}
