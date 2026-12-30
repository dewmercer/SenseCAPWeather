// seeed_studio/indicator/main/ui/qr_view.c
// Purpose:
//   Implementation of ui/qr_view.h, with the QR code generator that comes with LVGL.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "ui/qr_view.h"

#include <string.h>

// The white margin on each side, pixels: four of a code's smallest squares at the sizes used here.
#define MARGIN 14

// See qr_view.h.
lv_obj_t *qr_view_create(lv_obj_t *parent, lv_coord_t size, const char *text)
{
    lv_obj_t *view = lv_obj_create(parent);
    lv_obj_set_size(view, size, size);
    lv_obj_clear_flag(view, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(view, 0, 0);
    lv_obj_set_style_border_width(view, 0, 0);
    lv_obj_set_style_radius(view, 0, 0);
    lv_obj_set_style_bg_color(view, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(view, LV_OPA_COVER, 0);
    lv_obj_center(lv_qrcode_create(view, size - 2 * MARGIN, lv_color_black(), lv_color_white()));
    qr_view_set(view, text);
    return view;
}

// See qr_view.h.
void qr_view_set(lv_obj_t *view, const char *text)
{
    lv_qrcode_update(lv_obj_get_child(view, 0), text, strlen(text));
}
