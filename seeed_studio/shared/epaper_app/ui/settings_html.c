// seeed_studio/shared/epaper_app/ui/settings_html.c
// Purpose:
//   Implementation of ui/settings_html.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "ui/settings_html.h"

#include <stdio.h>
#include <string.h>

#include "format/i18n.h"
#include "model/prefs.h"
#include "model/unit_form.h"
#include "ui/pages.h"

// Names shown for the forecast models, in PREFS_MODELS order, as in the phone apps.
static const char *const MODELS[] = {"Open-Meteo Best Match", "ECMWF IFS", "NOAA GFS", "DWD ICON",
                                     "Environment Canada GEM", "M\xC3\xA9t\xC3\xA9o-France", "UK Met Office", "JMA"};

// Adds a list of refresh intervals. w: the page. label: English. name: the
// field. minutes: the current one. Returns: nothing (void).
static void refresh(html_t *w, const char *label, const char *name, int minutes)
{
    html_add(w, "<label>%<select name=%>", tr(label), name);
    for (int i = 0; i < SCHEDULE_REFRESH_COUNT; i++) {
        const int each = SCHEDULE_REFRESH_MIN[i];
        char value[8], text[16];
        snprintf(value, sizeof(value), "%d", each);
        snprintf(text, sizeof(text), each < 60 ? "%d min" : "%d h", each < 60 ? each : each / 60);
        html_option(w, value, text, each == minutes);
    }
    html_raw(w, "</select></label>");
}

// See settings_html.h.
void settings_html_write_pages(html_t *w, const page_order_t *order)
{
    html_add(w, "<h2>%</h2>", tr("Page Order"));
    for (int i = 0; i < PAGE_ORDER_COUNT; i++) {
        const char number[2] = {(char)('1' + i), '\0'};
        html_add(w, "<label>%<select name=page%>", number, number);
        for (int page = 0; page < PAGE_ORDER_COUNT; page++) {
            const char value[2] = {(char)('0' + page), '\0'};
            html_option(w, value, pages_title((page_t)page), order->page[i] == page);
        }
        html_raw(w, "</select></label>");
    }
    html_add(w, "<p>%</p>", tr("Choose each page once. The About page is always last."));
}

// Adds the lists that choose the charts. w: the page. chosen: the current ones.
// Returns: nothing (void).
static void charts(html_t *w, const charts_t *chosen)
{
    html_add(w, "<h2>%</h2>", tr("Charts"));
    for (int slot = 0; slot < CHARTS_MAX; slot++) {
        char number[12];
        snprintf(number, sizeof(number), "%d", slot + 1);
        html_add(w, "<label>%<select name=chart%>", number, number);
        html_option(w, "", tr("None"), slot >= chosen->count);
        for (int kind = 0; kind < CHART_KINDS; kind++) {
            html_option(w, CHARTS[kind].id, tr(CHARTS[kind].title), slot < chosen->count && chosen->kind[slot] == kind);
        }
        html_raw(w, "</select></label>");
    }
}

// See settings_html.h.
void settings_html_write(html_t *w, const web_settings_t *s, const board_profile_t *profile)
{
    unit_form_write(w, &s->units);

    html_add(w, "<h2>%</h2><select name=model aria-label=\"%\">", tr("Forecast Source"), tr("Forecast Source"));
    html_option(w, "", tr("Automatic (NWS, then Open-Meteo)"), s->model[0] == '\0');
    for (int i = 0; i < PREFS_MODEL_COUNT; i++) html_option(w, PREFS_MODELS[i], MODELS[i], strcmp(PREFS_MODELS[i], s->model) == 0);
    html_raw(w, "</select>");

    if (!board_profile_small(profile)) {
        charts(w, &s->charts);
        settings_html_write_pages(w, &s->pages);
    }
    html_add(w, "<h2>%</h2>", tr("Screen Refresh"));
    if (profile->battery) {
        refresh(w, "On battery, every", "refresh_battery", s->refresh.battery);
        html_add(w, "<p class='m e'>%</p>", tr("Refreshing more often drains the battery faster."));
    }
    refresh(w, "On USB power, every", "refresh_usb", s->refresh.usb);
    html_add(w, "<p>%</p>", tr(profile->refresh));
    if (profile->always_on_option) {
        html_add(w, "<label>%<select name=always_on>", tr("Always On (Wall Charger)"));
        html_option(w, "0", tr("Off"), !s->always_on);
        html_option(w, "1", tr("On"), s->always_on);
        html_add(w, "</select></label><p>%</p>",
            tr("Leave this off on battery. When it's on, the screen updates as on USB power and Wi-Fi stays on."));
    }
}
