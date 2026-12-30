// seeed_studio/shared/epaper_app/ui/page_about.c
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
#define QR_BOX 100
#define QR_QUIET 16
// Heights of the introduction and of the settings section, pixels.
#define INTRO_HEIGHT 126
#define SETTINGS_HEIGHT 132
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
// The profile's screen_credits go between the two lists.
static const char *const SOFTWARE[] = {
    "ESP-IDF, Espressif (Apache-2.0)",
    "FreeRTOS, cJSON (MIT)",
    "Apache NimBLE, Mbed TLS (Apache-2.0)",
    "lwIP, wpa_supplicant, protobuf-c (BSD)",
    NULL,
};
static const char *const MORE_SOFTWARE[] = {
    "Montserrat, Noto Sans SC (SIL OFL 1.1)",
    "QR Code generator, Project Nayuki (MIT)",
    NULL,
};

// Draws a list of credits in the second column. y: of the first line.
// credits: the lines, then NULL. Returns: y of the line after the last.
static int software(int y, const char *const *credits)
{
    for (; *credits != NULL; credits++, y += LINE) {
        gfx_text_fit(RIGHT, y, RIGHT_WIDTH, &FONT_15, INK_BLACK, ALIGN_LEFT, *credits);
    }
    return y;
}

// Draws where to change the settings in a web browser, with a QR code for the
// address. top: first free y. s: for the time zone. c: device state.
// Returns: nothing (void).
static void web_settings(int top, const snapshot_t *s, const page_context_t *c)
{
    const int qr = GFX_WIDTH - QR_QUIET - QR_BOX, width = qr - QR_QUIET - LEFT;
    char text[96], until[24];
    gfx_text_fit(LEFT, top + 24, width, &FONT_18, INK_RED, ALIGN_LEFT, tr("Settings in a Web Browser"));
    if (c->address[0] == '\0') {
        gfx_text_wrap(LEFT, top + 50, GFX_WIDTH - 2 * LEFT, 3, &FONT_18, INK_BLACK, ALIGN_LEFT,
                      tr(c->usb ? "No Connection" : c->profile->web_off));
        return;
    }
    // Over HTTP, as phones balk at the device's own certificate.
    snprintf(text, sizeof(text), "http://%s/", c->address);
    qr_draw(qr, top + (SETTINGS_HEIGHT - QR_BOX) / 2, QR_BOX, text);
    snprintf(text, sizeof(text), "http://%s", c->address);
    gfx_text(LEFT, top + 50, &FONT_18, INK_BLUE, ALIGN_LEFT, text);
    snprintf(text, sizeof(text), "https://%s", c->address);
    gfx_text(LEFT, top + 74, &FONT_18, INK_BLUE, ALIGN_LEFT, text);
    // The device signs its own certificate, which browsers don't trust.
    const int note = LEFT + gfx_text_width(&FONT_18, text) + 8;
    gfx_text_fit(note, top + 74, LEFT + width - note, &FONT_15, INK_BLACK, ALIGN_LEFT,
                 tr("(your browser may show a security alert)"));
    if (c->pin[0] != '\0') snprintf(text, sizeof(text), "PIN: %s", c->pin);
    gfx_text_fit(LEFT, top + 98, width, &FONT_18, INK_BLACK, ALIGN_LEFT,
                 c->pin[0] != '\0' ? text : tr("PIN: the one you set"));
    if (c->web_until > 0) {
        text_time(c->web_until, s->utc_offset_s, until, sizeof(until));
        snprintf(text, sizeof(text), tr("Until %s"), until);
        gfx_text(LEFT, top + 122, &FONT_18, INK_BLACK, ALIGN_LEFT, text);
    }
}

// See pages.h.
void page_about_draw(int top, const snapshot_t *s, const page_context_t *c)
{
    char version[48], text[96];
    const int width = GFX_WIDTH - 2 * LEFT;
    gfx_text(LEFT, top + 36, &FONT_36, INK_BLACK, ALIGN_LEFT, "SenseCAP Weather");
    snprintf(version, sizeof(version), tr("Version %s"), c->version);
    snprintf(text, sizeof(text), "%s   Copyright \xC2\xA9 2026 David Mercer", version);
    gfx_text(LEFT + width, top + 18, &FONT_15, INK_BLACK, ALIGN_RIGHT, text);
    gfx_text(LEFT + width, top + 38, &FONT_18, INK_BLUE, ALIGN_RIGHT, SOURCE_URL);
    int y = top + 60;
    y += LINE * gfx_text_wrap(LEFT, y, width, 2, &FONT_15, INK_BLACK, ALIGN_LEFT,
        tr("See your SenseCAP weather station's live readings, with forecasts, weather alerts and air quality."));
    y += 4;
    gfx_text_wrap(LEFT, y, width, 2, &FONT_15, INK_BLACK, ALIGN_LEFT,
        tr("SenseCAP Weather firmware is free for noncommercial use under the PolyForm Noncommercial License 1.0.0. "
           "Commercial use needs a separate agreement."));

    top += INTRO_HEIGHT;
    gfx_rect(0, top, GFX_WIDTH, 1, INK_BLACK);
    web_settings(top, s, c);
    top += SETTINGS_HEIGHT;
    gfx_rect(0, top, GFX_WIDTH, 1, INK_BLACK);
    gfx_text_fit(LEFT, top + 22, LEFT_WIDTH, &FONT_18, INK_RED, ALIGN_LEFT, tr("Data Sources"));
    gfx_text_fit(RIGHT, top + 22, RIGHT_WIDTH, &FONT_18, INK_RED, ALIGN_LEFT, tr("Third-Party Software"));
    y = top + 44;
    for (size_t i = 0; i < sizeof(SERVICES) / sizeof(SERVICES[0]); i++) {
        gfx_text_fit(LEFT, y, LEFT_WIDTH, &FONT_18, INK_BLACK, ALIGN_LEFT, SERVICES[i][0]);
        y += LINE;
        y += LINE * gfx_text_wrap(LEFT, y, LEFT_WIDTH, 2, &FONT_15, INK_BLACK, ALIGN_LEFT, tr(SERVICES[i][1])) + 2;
    }
    software(software(software(top + 44, SOFTWARE), c->profile->screen_credits), MORE_SOFTWARE);
}
