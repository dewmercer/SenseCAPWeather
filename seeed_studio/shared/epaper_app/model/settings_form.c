// seeed_studio/shared/epaper_app/model/settings_form.c
// Purpose:
//   Implementation of model/settings_form.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "model/settings_form.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "model/prefs.h"
#include "model/unit_form.h"
#include "model/web_form.h"

// Reads a refresh interval. body, key: as in web_form_value(). minutes: the
// current one, replaced if the field holds one on offer. Returns: nothing (void).
static void refresh_choice(const char *body, const char *key, uint16_t *minutes)
{
    char value[8];
    if (!web_form_value(body, key, value, sizeof(value))) return;
    const long chosen = strtol(value, NULL, 10);
    if (schedule_refresh_valid(chosen)) *minutes = (uint16_t)chosen;
}

// See settings_form.h.
bool web_form_pages(const char *body, page_order_t *order)
{
    page_order_t chosen = {.count = PAGE_ORDER_COUNT};
    char key[8], value[2];
    for (int i = 0; i < PAGE_ORDER_COUNT; i++) {
        snprintf(key, sizeof(key), "page%d", i + 1);
        if (!web_form_value(body, key, value, sizeof(value))) return false;
        chosen.page[i] = (uint8_t)(value[0] - '0'); // page_order_valid() checks it
    }
    if (!page_order_valid(&chosen)) return false;
    *order = chosen;
    return true;
}

// See settings_form.h.
bool web_form_settings(const char *body, web_settings_t *settings)
{
    char ids[CHARTS_TEXT_MAX + 1] = "", key[8], value[32];
    bool offered = false; // a small screen's form has no charts
    for (int i = 0; i < CHARTS_MAX; i++) {
        snprintf(key, sizeof(key), "chart%d", i + 1);
        if (!web_form_value(body, key, value, 5)) continue;
        offered = true;
        if (value[0] == '\0') continue;
        strcat(ids, value);
        strcat(ids, ",");
    }
    const charts_t charts = charts_parse(ids);
    if (offered && charts.count == 0) return false;
    if (offered) settings->charts = charts;

    unit_form_read(body, &settings->units);
    refresh_choice(body, "refresh_battery", &settings->refresh.battery);
    refresh_choice(body, "refresh_usb", &settings->refresh.usb);
    if (web_form_value(body, "always_on", value, sizeof(value)) && (value[0] == '0' || value[0] == '1') && value[1] == '\0') {
        settings->always_on = value[0] == '1';
    }
    const int model = web_form_choice(body, "model", PREFS_MODELS, PREFS_MODEL_COUNT, -1);
    if (model >= 0) strcpy(settings->model, PREFS_MODELS[model]);
    else if (web_form_value(body, "model", value, sizeof(value)) && value[0] == '\0') settings->model[0] = '\0';
    return true;
}
