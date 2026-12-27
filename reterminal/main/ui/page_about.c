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
#include "ui/text_format.h"

// Where the source code is. SOURCE_QR encodes the same address with https:// in front.
#define SOURCE_URL "github.com/dewmercer/SenseCAPWeather"
// Modules along each side of the QR code.
#define QR_SIZE 29
// Pixels to a module.
#define QR_SCALE 4
// Left margin, and the second column's left edge, pixels.
#define LEFT 12
#define RIGHT 470
// Widths of the two columns, pixels.
#define LEFT_WIDTH (RIGHT - LEFT - 16)
#define RIGHT_WIDTH (GFX_WIDTH - RIGHT - LEFT)
// Distance between lines of small text, pixels.
#define LINE 18

// QR code (version 3, error correction L) for https://SOURCE_URL. One row to
// an entry; bit QR_SIZE - 1 is the leftmost module, and 1 is black.
static const uint32_t SOURCE_QR[QR_SIZE] = {
    0x1FD57F7F, 0x104F5C41, 0x175C955D, 0x175D695D, 0x17531A5D, 0x10464741,
    0x1FD5557F, 0x00052C00, 0x1E575E9D, 0x0C253371, 0x17CF11A6, 0x0A0CC3D1,
    0x015DE80C, 0x0B137A47, 0x0F568B47, 0x089243F2, 0x16E9971A, 0x0138E02E,
    0x17F06174, 0x072A7C74, 0x0B607DFC, 0x0014911F, 0x1FC8535A, 0x10478119,
    0x174BEDF5, 0x175E72B9, 0x175CCD25, 0x105F41AA, 0x1FDF9FC2,
};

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
};

// Draws SOURCE_QR. x, y: its top left corner. The white page around it serves
// as the quiet zone, which must be at least 4 modules. Returns: nothing (void).
static void source_qr(int x, int y)
{
    for (int row = 0; row < QR_SIZE; row++) {
        for (int column = 0; column < QR_SIZE; column++) {
            if (SOURCE_QR[row] >> (QR_SIZE - 1 - column) & 1) {
                gfx_rect(x + column * QR_SCALE, y + row * QR_SCALE, QR_SCALE, QR_SCALE, INK_BLACK);
            }
        }
    }
}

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
    const int qr = QR_SIZE * QR_SCALE, quiet = 4 * QR_SCALE;
    source_qr(GFX_WIDTH - quiet - qr, top + quiet);

    const int width = GFX_WIDTH - 2 * quiet - qr - LEFT;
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
    for (size_t i = 0; i < sizeof(SOFTWARE) / sizeof(SOFTWARE[0]); i++, y += 19) {
        gfx_text_fit(RIGHT, y, RIGHT_WIDTH, &FONT_15, INK_BLACK, ALIGN_LEFT, SOFTWARE[i]);
    }
}
