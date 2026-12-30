// seeed_studio/shared/device_web/ui/html.h
// Purpose:
//   Writes HTML into a buffer, escaping what needs it.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stddef.h>

// A page being built. Set out and size, and the rest to 0.
typedef struct {
    char *out;     // the buffer
    size_t size;   // its size, bytes
    size_t length; // bytes used; size or more once something didn't fit
} html_t;

// Part of a page that an app writes.
typedef struct {
    // Adds it. page: the page. context: as below. Returns: nothing (void).
    // NULL if there's no such part.
    void (*write)(html_t *page, const void *context);
    const void *context; // passed to write(); may be NULL
} html_part_t;

// Adds text as it is. page: the page. text: HTML. Returns: nothing (void).
void html_raw(html_t *page, const char *text);

// Adds HTML with each "%" replaced by the next argument, escaped.
// page: the page. html: the template. ...: one const char * for each "%". Returns: nothing (void).
void html_add(html_t *page, const char *html, ...);

// Adds one choice of a list. page: the page. value: what's sent. label: what's
// shown. selected: the current choice. Returns: nothing (void).
void html_option(html_t *page, const char *value, const char *label, bool selected);

// Adds a labelled list. page: the page. label: as shown. name: the field.
// values/labels/count: the choices. selected: index of the current one. Returns: nothing (void).
void html_choice(html_t *page, const char *label, const char *name, const char *const *values, const char *const *labels,
                 int count, int selected);
