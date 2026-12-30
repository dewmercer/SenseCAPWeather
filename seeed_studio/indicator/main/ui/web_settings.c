// seeed_studio/indicator/main/ui/web_settings.c
// Purpose:
//   Implementation of ui/web_settings.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "ui/web_settings.h"

#include "format/i18n.h"
#include "model/unit_form.h"
#include "model/web_form.h"

// Number of entries in an array.
#define COUNT(array) ((int)(sizeof(array) / sizeof((array)[0])))
// Most choices any list here has.
#define CHOICES_MAX 5

// What the form sends for each choice, in its enum's order, and what's shown
// (English, translated when written; the same words as ui/settings_screen.c).
static const char *const THEME[] = {"light", "dark"};
static const char *const THEME_LABELS[] = {"Light", "Dark"};
static const char *const TIMEOUT[] = {"10s", "30s", "1min", "10min", "off"};
static const char *const TIMEOUT_LABELS[] = {"10s", "30s", "1 min", "10 min", "Off"};
static const char *const BRIGHTNESS[] = {"25", "50", "75", "100"};
static const char *const BRIGHTNESS_LABELS[] = {"25%", "50%", "75%", "100%"};
static const char *const NIGHT[] = {"off", "9pm", "10pm", "11pm"};
static const char *const NIGHT_LABELS[] = {"Off", "9p-6a", "10p-7a", "11p-7a"};
static const char *const ARROWS[] = {"from", "to"};
static const char *const ARROWS_LABELS[] = {"Coming from", "Going to"};

// Adds a list with translated labels. page: the page. label: its English label.
// name: the field. values/labels/count: the choices, at most CHOICES_MAX.
// selected: index of the current one. Returns: nothing (void).
static void choice(html_t *page, const char *label, const char *name, const char *const *values, const char *const *labels,
                   int count, int selected)
{
    const char *translated[CHOICES_MAX];
    for (int i = 0; i < count; i++) translated[i] = tr(labels[i]);
    html_choice(page, tr(label), name, values, translated, count, selected);
}

// See web_settings.h.
void web_settings_write(html_t *page, const web_settings_values_t *values)
{
    unit_form_write(page, &values->units);
    html_add(page, "<h2>%</h2>", tr("Dashboard"));
    choice(page, "Appearance", "theme", THEME, THEME_LABELS, COUNT(THEME), (int)values->theme);
    choice(page, "Screen Timeout", "timeout", TIMEOUT, TIMEOUT_LABELS, COUNT(TIMEOUT), (int)values->timeout);
    choice(page, "Brightness", "brightness", BRIGHTNESS, BRIGHTNESS_LABELS, COUNT(BRIGHTNESS), (int)values->brightness);
    choice(page, "Night Dimming", "night", NIGHT, NIGHT_LABELS, COUNT(NIGHT), (int)values->night);
    choice(page, "Wind Arrows", "arrows", ARROWS, ARROWS_LABELS, COUNT(ARROWS), (int)values->arrows);
}

// See web_settings.h.
void web_settings_read(const char *body, web_settings_values_t *values)
{
    unit_form_read(body, &values->units);
    values->theme = (app_theme_t)web_form_choice(body, "theme", THEME, COUNT(THEME), (int)values->theme);
    values->timeout = (screen_timeout_t)web_form_choice(body, "timeout", TIMEOUT, COUNT(TIMEOUT), (int)values->timeout);
    values->brightness = (brightness_level_t)web_form_choice(body, "brightness", BRIGHTNESS, COUNT(BRIGHTNESS), (int)values->brightness);
    values->night = (night_dim_t)web_form_choice(body, "night", NIGHT, COUNT(NIGHT), (int)values->night);
    values->arrows = (wind_arrow_convention_t)web_form_choice(body, "arrows", ARROWS, COUNT(ARROWS), (int)values->arrows);
}
