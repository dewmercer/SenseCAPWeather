// seeed_studio/indicator/main/ui/setup_qr_screen.c
// Purpose:
//   Implementation of ui/setup_qr_screen.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "ui/setup_qr_screen.h"

#include <stdio.h>

#include "fonts/sensecap_fonts.h"
#include "format/i18n.h"
#include "lvgl.h"
#include "ui/qr_view.h"

// Width and height of each QR code with its margin, pixels.
#define QR_SIZE 196
// Widths of the whole screen's text and of one column, pixels.
#define TEXT_WIDTH 456
#define COLUMN_WIDTH 222
// From a column's top to its QR code, which leaves two lines for the heading, then
// to the two lines under it, and to its end, pixels. Fixed, so that the codes are
// level; flex containers inside one another let the text overlap them.
#define QR_TOP 38
#define FIRST_TOP (QR_TOP + QR_SIZE + 6)
#define SECOND_TOP (FIRST_TOP + 20)
#define COLUMN_HEIGHT (SECOND_TOP + 18)

// What Back calls. Set by setup_qr_screen_show().
static void (*s_on_back)(void);

// Click handler of the Back button, which is disabled as going back takes a
// moment. e: the event. Returns: nothing (void).
static void back_btn_cb(lv_event_t *e)
{
    lv_obj_add_state(lv_event_get_target(e), LV_STATE_DISABLED);
    s_on_back();
}

// Adds a line of small text, wrapped. parent: its container. width: pixels.
// text: already translated. Returns: the label.
static lv_obj_t *add_text(lv_obj_t *parent, lv_coord_t width, const char *text)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_width(label, width);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(label, &sensecap_latin_14, 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(label, text);
    return label;
}

// Makes a container that's only there for layout. parent: its container.
// width, height: pixels, or LV_SIZE_CONTENT. Returns: the container.
static lv_obj_t *add_box(lv_obj_t *parent, lv_coord_t width, lv_coord_t height)
{
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_remove_style_all(box);
    lv_obj_set_size(box, width, height);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    return box;
}

// Adds one of the two columns. row: their container. align: LV_ALIGN_TOP_LEFT
// or LV_ALIGN_TOP_RIGHT. step: its heading. qr: what the code holds. first,
// second: the lines under it. Returns: nothing (void).
static void add_column(lv_obj_t *row, lv_align_t align, const char *step, const char *qr, const char *first, const char *second)
{
    lv_obj_t *column = add_box(row, COLUMN_WIDTH, COLUMN_HEIGHT);
    lv_obj_align(column, align, 0, 0);
    add_text(column, COLUMN_WIDTH, step);
    lv_obj_align(qr_view_create(column, QR_SIZE, qr), LV_ALIGN_TOP_MID, 0, QR_TOP);
    lv_obj_align(add_text(column, COLUMN_WIDTH, first), LV_ALIGN_TOP_MID, 0, FIRST_TOP);
    lv_obj_align(add_text(column, COLUMN_WIDTH, second), LV_ALIGN_TOP_MID, 0, SECOND_TOP);
}

// See setup_qr_screen.h.
void setup_qr_screen_show(const web_setup_info_t *info, const char *address, void (*on_back)(void))
{
    char qr[128], first[64], second[64];
    s_on_back = on_back;
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(screen, 12, 0);
    lv_obj_set_style_pad_row(screen, 10, 0);

    lv_obj_t *header = add_box(screen, TEXT_WIDTH, LV_SIZE_CONTENT);
    lv_obj_t *back = lv_btn_create(header);
    lv_obj_add_event_cb(back, back_btn_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *back_label = lv_label_create(back);
    lv_obj_set_style_text_font(back_label, &sensecap_latin_14, 0);
    lv_label_set_text_fmt(back_label, LV_SYMBOL_LEFT " %s", tr("Back"));
    lv_obj_t *title = lv_label_create(header);
    lv_obj_align(title, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_text_font(title, &sensecap_latin_14, 0);
    lv_label_set_text(title, tr("Set Up SenseCAP Indicator"));

    add_text(screen, TEXT_WIDTH, tr("Scan these two QR codes, in order, with your phone's camera."));

    lv_obj_t *row = add_box(screen, TEXT_WIDTH, COLUMN_HEIGHT);
    snprintf(qr, sizeof(qr), "WIFI:T:WPA;S:%s;P:%s;;", info->network, info->password); // nothing in them needs escaping
    snprintf(first, sizeof(first), "Wi-Fi: %s", info->network);
    snprintf(second, sizeof(second), tr("Password: %s"), info->password);
    add_column(row, LV_ALIGN_TOP_LEFT, tr("1. Join the device's Wi-Fi network"), qr, first, second);
    snprintf(qr, sizeof(qr), "http://%s/", address);
    snprintf(second, sizeof(second), "PIN: %s", info->pin);
    add_column(row, LV_ALIGN_TOP_RIGHT, tr("2. Open the setup page"), qr, qr, second);

    add_text(screen, TEXT_WIDTH, tr("3. Sign in with the PIN, then enter your own Wi-Fi network and your SenseCAP details. If your phone says "
                                    "this network has no internet, stay connected."));

    lv_obj_t *previous = lv_scr_act();
    lv_scr_load(screen);
    lv_obj_del_async(previous);
}
