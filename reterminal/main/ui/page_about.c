// reterminal/main/ui/page_about.c
// Purpose:
//   The About page: what this is, its copyright and source code, where to change
//   its settings, and credits for the data services and open-source software.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include <stdio.h>

#include "format/i18n.h"
#include "ui/gfx.h"
#include "ui/pages.h"
#include "ui/qr.h"
#include "ui/text_format.h"

// Where the source code is.
#define SOURCE_URL "github.com/dewmercer/SenseCAPWeather"
// Longest side of the QR code for the web settings page, and the white margin
// it needs around it, pixels.
#define QR_BOX 125
#define QR_QUIET 20
// Left margin, and the second column's left edge, pixels.
#define LEFT 12
#define RIGHT 470
// Widths of the two columns, pixels.
#define LEFT_WIDTH (RIGHT - LEFT - 16)
#define RIGHT_WIDTH (GFX_WIDTH - RIGHT - LEFT)
// Distance between lines of small text, pixels.
#define LINE 18

// The data services, each with what it's used for (English, translated when
// drawn). Keep in step with the other platforms' About pages. Open-Meteo's
// CC BY 4.0 licence requires its credit.
static const char *const SERVICES[][2] = {
    {"SenseCAP (sensecap.seeed.cc)", "Station readings and history"},
    {"National Weather Service (weather.gov)", "Forecasts and weather alerts for the United States"},
    {"Open-Meteo.com", "Air quality, and forecasts outside the US or from a chosen model (CC BY 4.0)"},
};

// Other projects' software in this firmware, with its licence. Names, so not
// translated. Keep in step with README.md's "Credits and licences".
static const char *const SOFTWARE[] = {
    "ESP-IDF, Espressif (Apache-2.0)",
    "FreeRTOS (MIT)",
    "Apache NimBLE, Mbed TLS (Apache-2.0)",
    "lwIP, wpa_supplicant (BSD)",
    "protobuf-c (BSD), cJSON (MIT)",
    "Zephyr Project: screen driver (Apache-2.0)",
    "Waveshare: screen settings (MIT)",
    "Montserrat font (SIL OFL 1.1)",
    "QR Code generator, Project Nayuki (MIT)",
};

// Draws where to change the settings in a web browser. top: first free y.
// s: for the time zone. c: device state. Returns: nothing (void).
static void web_settings(int top, const snapshot_t *s, const page_context_t *c)
{
    const int width = GFX_WIDTH - 2 * LEFT;
    char text[96], until[24];
    gfx_text_fit(LEFT, top + 22, width / 2, &FONT_18, INK_RED, ALIGN_LEFT, tr("Settings in a Web Browser"));
    if (c->address[0] == '\0') {
        gfx_text_wrap(LEFT, top + 42, width, 2, &FONT_15, INK_BLACK, ALIGN_LEFT,
                      c->usb ? tr("No Connection")
                             : tr("To change settings in a web browser, press the green button on this page. Wi-Fi then "
                                  "stays on for 10 minutes."));
        return;
    }
    if (c->web_until > 0) {
        text_time(c->web_until, s->utc_offset_s, until, sizeof(until));
        snprintf(text, sizeof(text), tr("Until %s"), until);
        gfx_text(LEFT + width, top + 22, &FONT_18, INK_BLACK, ALIGN_RIGHT, text);
    }
    snprintf(text, sizeof(text), "https://%s", c->address);
    gfx_text(LEFT, top + 46, &FONT_18, INK_BLUE, ALIGN_LEFT, text);
    snprintf(text, sizeof(text), "http://%s", c->address);
    gfx_text(LEFT + 260, top + 46, &FONT_18, INK_BLUE, ALIGN_LEFT, text);
    if (c->pin[0] != '\0') snprintf(text, sizeof(text), "PIN: %s", c->pin);
    gfx_text_fit(LEFT + width, top + 46, width - 520, &FONT_18, INK_BLACK, ALIGN_RIGHT,
                 c->pin[0] != '\0' ? text : tr("PIN: the one you set"));
}

// See pages.h.
void page_about_draw(int top, const snapshot_t *s, const page_context_t *c)
{
    char text[64];
    const int qr = GFX_WIDTH - QR_QUIET - QR_BOX;
    int width = GFX_WIDTH - 2 * LEFT;
    if (c->address[0] != '\0') { // over HTTP, as phones balk at the device's own certificate
        snprintf(text, sizeof(text), "http://%s/", c->address);
        qr_draw(qr, top + QR_QUIET - 4, QR_BOX, text);
        gfx_text_fit(qr + QR_BOX / 2, top + 166, QR_BOX + 2 * QR_QUIET, &FONT_15, INK_BLACK, ALIGN_CENTER, tr("Settings"));
        width = qr - QR_QUIET - LEFT;
    }
    gfx_text(LEFT, top + 36, &FONT_36, INK_BLACK, ALIGN_LEFT, "SenseCAP Weather");
    snprintf(text, sizeof(text), tr("Version %s"), c->version);
    gfx_text(LEFT, top + 60, &FONT_18, INK_BLACK, ALIGN_LEFT, text);
    gfx_text(LEFT + width, top + 60, &FONT_18, INK_BLACK, ALIGN_RIGHT, "Copyright \xC2\xA9 2026 David Mercer");
    int y = top + 84;
    y += LINE * gfx_text_wrap(LEFT, y, width, 2, &FONT_15, INK_BLACK, ALIGN_LEFT,
        tr("See your SenseCAP weather station's live readings, with forecasts, weather alerts and air quality."));
    y += 4;
    y += LINE * gfx_text_wrap(LEFT, y, width, 2, &FONT_15, INK_BLACK, ALIGN_LEFT,
        tr("SenseCAP Weather firmware is free for noncommercial use under the PolyForm Noncommercial License 1.0.0. "
           "Commercial use needs a separate agreement."));
    gfx_text(LEFT, y + 4, &FONT_18, INK_BLUE, ALIGN_LEFT, SOURCE_URL);

    top += 176;
    gfx_rect(0, top, GFX_WIDTH, 1, INK_BLACK);
    web_settings(top, s, c);
    top += 66;
    gfx_rect(0, top, GFX_WIDTH, 1, INK_BLACK);
    gfx_text_fit(LEFT, top + 22, LEFT_WIDTH, &FONT_18, INK_RED, ALIGN_LEFT, tr("Data Sources"));
    gfx_text_fit(RIGHT, top + 22, RIGHT_WIDTH, &FONT_18, INK_RED, ALIGN_LEFT, tr("Third-Party Software"));
    y = top + 44;
    for (size_t i = 0; i < sizeof(SERVICES) / sizeof(SERVICES[0]); i++) {
        gfx_text_fit(LEFT, y, LEFT_WIDTH, &FONT_18, INK_BLACK, ALIGN_LEFT, SERVICES[i][0]);
        y += LINE;
        y += LINE * gfx_text_wrap(LEFT, y, LEFT_WIDTH, 2, &FONT_15, INK_BLACK, ALIGN_LEFT, tr(SERVICES[i][1])) + 5;
    }
    y = top + 44;
    for (size_t i = 0; i < sizeof(SOFTWARE) / sizeof(SOFTWARE[0]); i++, y += LINE) {
        gfx_text_fit(RIGHT, y, RIGHT_WIDTH, &FONT_15, INK_BLACK, ALIGN_LEFT, SOFTWARE[i]);
    }
}
