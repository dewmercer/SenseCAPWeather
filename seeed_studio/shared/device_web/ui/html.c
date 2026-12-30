// seeed_studio/shared/device_web/ui/html.c
// Purpose:
//   Implementation of ui/html.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "ui/html.h"

#include <stdarg.h>
#include <string.h>

// See html.h.
void html_raw(html_t *page, const char *text)
{
    const size_t length = strlen(text);
    if (page->length + length < page->size) memcpy(page->out + page->length, text, length + 1);
    else page->length = page->size; // full from here on
    page->length += length;
}

// Adds text with HTML's special characters escaped. page: the page. text: plain. Returns: nothing (void).
static void escaped(html_t *page, const char *text)
{
    for (; *text != '\0'; text++) {
        const char one[2] = {*text, '\0'};
        html_raw(page, *text == '&' ? "&amp;" : *text == '<' ? "&lt;" : *text == '>' ? "&gt;" : *text == '"' ? "&quot;"
             : *text == '\'' ? "&#39;" : one);
    }
}

// See html.h.
void html_add(html_t *page, const char *html, ...)
{
    va_list args;
    va_start(args, html);
    for (; *html != '\0'; html++) {
        const char one[2] = {*html, '\0'};
        if (*html == '%') escaped(page, va_arg(args, const char *));
        else html_raw(page, one);
    }
    va_end(args);
}

// See html.h.
void html_option(html_t *page, const char *value, const char *label, bool selected)
{
    html_add(page, selected ? "<option value=\"%\" selected>%</option>" : "<option value=\"%\">%</option>", value, label);
}

// See html.h.
void html_choice(html_t *page, const char *label, const char *name, const char *const *values, const char *const *labels,
                 int count, int selected)
{
    html_add(page, "<label>%<select name=%>", label, name);
    for (int i = 0; i < count; i++) html_option(page, values[i], labels[i], i == selected);
    html_raw(page, "</select></label>");
}
