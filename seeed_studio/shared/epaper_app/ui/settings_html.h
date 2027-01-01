// seeed_studio/shared/epaper_app/ui/settings_html.h
// Purpose:
//   The e-paper displays' part of the web settings page.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include "model/board_profile.h"
#include "model/settings_form.h"
#include "ui/html.h"

// Adds the units, forecast, charts, page order and refresh fields, without those
// that mean nothing on a small screen or without a battery. w: the page.
// s: current settings. profile: the device. Returns: nothing (void).
void settings_html_write(html_t *w, const web_settings_t *s, const board_profile_t *profile);

// Adds only the lists that put the pages in order, which the setup page has
// too. w: the page. order: the current one; any values, as it may be a wrong
// choice to correct. Returns: nothing (void).
void settings_html_write_pages(html_t *w, const page_order_t *order);
