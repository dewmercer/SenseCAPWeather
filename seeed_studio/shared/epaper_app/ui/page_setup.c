// seeed_studio/shared/epaper_app/ui/page_setup.c
// Purpose:
//   The first-time setup screen: how to join the device's own network and open its
//   setup page, or pair from the phone app.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include <stdio.h>

#include "format/i18n.h"
#include "ui/gfx.h"
#include "ui/pages.h"
#include "ui/qr.h"
#include "ui/small_pages.h"

// Left margin, the second column's left edge, and a column's width, pixels.
#define LEFT 24
#define RIGHT 412
#define COLUMN 364
// Top and longest side of the QR codes, pixels.
#define QR_TOP 126
#define QR_BOX 176

// See pages.h.
void pages_draw_setup(const setup_context_t *c)
{
    if (gfx_width() < BOARD_PROFILE_FULL_WIDTH) {
        small_pages_draw_setup(c);
        return;
    }
    char text[320];
    const int width = GFX_WIDTH - 2 * LEFT;
    gfx_clear(INK_WHITE);
    gfx_text_fit(LEFT, 44, width, &FONT_36, INK_BLACK, ALIGN_LEFT, tr(c->heading));
    gfx_text_fit(LEFT, 74, width, &FONT_18, INK_BLACK, ALIGN_LEFT, tr("Scan these two QR codes, in order, with your phone's camera."));

    gfx_text_fit(LEFT, 108, COLUMN, &FONT_18, INK_RED, ALIGN_LEFT, tr("1. Join the device's Wi-Fi network"));
    // Neither value has characters this format would need escaped.
    snprintf(text, sizeof(text), "WIFI:T:WPA;S:%s;P:%s;;", c->network, c->password);
    qr_draw(LEFT, QR_TOP, QR_BOX, text);
    snprintf(text, sizeof(text), "Wi-Fi: %s", c->network);
    gfx_text_fit(LEFT, 328, COLUMN, &FONT_18, INK_BLACK, ALIGN_LEFT, text);
    snprintf(text, sizeof(text), tr("Password: %s"), c->password);
    gfx_text_fit(LEFT, 352, COLUMN, &FONT_18, INK_BLACK, ALIGN_LEFT, text);

    gfx_text_fit(RIGHT, 108, COLUMN, &FONT_18, INK_RED, ALIGN_LEFT, tr("2. Open the setup page"));
    snprintf(text, sizeof(text), "http://%s/", c->address);
    qr_draw(RIGHT, QR_TOP, QR_BOX, text);
    gfx_text_fit(RIGHT, 328, COLUMN, &FONT_18, INK_BLUE, ALIGN_LEFT, text);
    snprintf(text, sizeof(text), "PIN: %s", c->pin);
    gfx_text_fit(RIGHT, 352, COLUMN, &FONT_18, INK_BLACK, ALIGN_LEFT, text);

    gfx_text_wrap(LEFT, 384, width, 2, &FONT_18, INK_BLACK, ALIGN_LEFT,
                  tr("3. Sign in with the PIN, then enter your own Wi-Fi network and your SenseCAP details. If your phone says "
                     "this network has no internet, stay connected."));
    gfx_rect(LEFT, 420, width, 1, INK_BLACK);
    snprintf(text, sizeof(text),
             tr("In the SenseCAP Weather app on your phone, choose Add SenseCAP Indicator or ePaper Display, then pick %s."), c->device);
    const int label = gfx_text_width(&FONT_15, tr("Or with the app:")) + 10;
    gfx_text(LEFT, 444, &FONT_15, INK_RED, ALIGN_LEFT, tr("Or with the app:"));
    gfx_text_wrap(LEFT + label, 444, width - label, 2, &FONT_15, INK_BLACK, ALIGN_LEFT, text);
}
