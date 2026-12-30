// seeed_studio/shared/epaper_app/ui/web_page.c
// Purpose:
//   Implementation of ui/web_page.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "ui/web_page.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "board/board_config.h"
#include "format/i18n.h"
#include "ui/pages.h"

// Names shown for the units, in the order of the PREFS_ lists. Symbols, so not translated.
static const char *const TEMPERATURE[] = {"\xC2\xB0" "C", "\xC2\xB0" "F"};
static const char *const PRESSURE[] = {"inHg", "mmHg", "hPa"};
static const char *const SPEED[] = {"m/s", "kn", "mph", "km/h", "smoots/fortnight"};
static const char *const RAIN[] = {"mm", "in", "smoots"};
// Names shown for the forecast models, in PREFS_MODELS order, as in the phone apps.
static const char *const MODELS[] = {"Open-Meteo Best Match", "ECMWF IFS", "NOAA GFS", "DWD ICON",
                                     "Environment Canada GEM", "M\xC3\xA9t\xC3\xA9o-France", "UK Met Office", "JMA"};
// Each language's name in itself, in i18n_lang_t order, so anyone can find theirs.
static const char *const LANGUAGES[] = {"English", "Fran\303\247ais", "Deutsch", "Espa\xC3\xB1ol", "Italiano",
                                        "Nederlands", "Portugu\xC3\xAAs (Brasil)", "Portugu\xC3\xAAs (Portugal)",
                                        "\347\256\200\344\275\223\344\270\255\346\226\207"};
_Static_assert(sizeof(LANGUAGES) / sizeof(LANGUAGES[0]) == I18N_LANG_COUNT, "a name for each language");
// Everything before the page's title.
static const char HEAD[] =
    "<meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><style>"
    ":root{color-scheme:light dark}body{font:16px/1.45 system-ui,sans-serif;max-width:30rem;margin:auto;padding:1rem}"
    "h1{font-size:1.5rem}h2{font-size:1.15rem;margin:2rem 0 .5rem}label{display:block;margin:.75rem 0}"
    "select,input,button{display:block;box-sizing:border-box;width:100%;font:inherit;padding:.6rem;margin-top:.25rem}"
    // System menus can be see-through (macOS), so draw a solid list where the browser can.
    "select,option{background:Canvas;color:CanvasText}"
    "@supports(appearance:base-select){select,::picker(select){appearance:base-select}"
    "select{display:flex;border:1px solid GrayText;border-radius:4px}"
    "::picker(select){background:Canvas;color:CanvasText;border:1px solid GrayText;border-radius:4px;opacity:1}"
    "option{padding:.5rem}}"
    "button{margin-top:1rem;font-weight:600;cursor:pointer}"
    ".m{padding:.75rem;border-left:4px solid #2e7d32}.e{border-color:#c62828}</style>";

// A page being built.
typedef struct {
    char *out;     // the buffer
    size_t size;   // its size, bytes
    size_t length; // bytes used; size or more once something didn't fit
} writer_t;

// Adds text as it is. w: the page. text: HTML. Returns: nothing (void).
static void raw(writer_t *w, const char *text)
{
    const size_t length = strlen(text);
    if (w->length + length < w->size) memcpy(w->out + w->length, text, length + 1);
    else w->length = w->size; // full from here on
    w->length += length;
}

// Adds text with HTML's special characters escaped. w: the page. text: plain. Returns: nothing (void).
static void escaped(writer_t *w, const char *text)
{
    for (; *text != '\0'; text++) {
        const char one[2] = {*text, '\0'};
        raw(w, *text == '&' ? "&amp;" : *text == '<' ? "&lt;" : *text == '>' ? "&gt;" : *text == '"' ? "&quot;"
             : *text == '\'' ? "&#39;" : one);
    }
}

// Adds HTML with each "%" replaced by the next argument, escaped.
// w: the page. html: the template. ...: one const char * for each "%". Returns: nothing (void).
static void add(writer_t *w, const char *html, ...)
{
    va_list args;
    va_start(args, html);
    for (; *html != '\0'; html++) {
        const char one[2] = {*html, '\0'};
        if (*html == '%') escaped(w, va_arg(args, const char *));
        else raw(w, one);
    }
    va_end(args);
}

// Adds one choice of a list. w: the page. value: what's sent. label: what's
// shown. selected: the current choice. Returns: nothing (void).
static void option(writer_t *w, const char *value, const char *label, bool selected)
{
    add(w, selected ? "<option value=\"%\" selected>%</option>" : "<option value=\"%\">%</option>", value, label);
}

// Adds a list of units. w: the page. label: English. name: the field.
// values/labels/count: the choices. selected: index of the current one. Returns: nothing (void).
static void units(writer_t *w, const char *label, const char *name, const char *const *values, const char *const *labels,
                  int count, int selected)
{
    add(w, "<label>%<select name=%>", tr(label), name);
    for (int i = 0; i < count; i++) option(w, values[i], labels[i], i == selected);
    raw(w, "</select></label>");
}

// Adds a list of refresh intervals. w: the page. label: English. name: the
// field. minutes: the current one. Returns: nothing (void).
static void refresh(writer_t *w, const char *label, const char *name, int minutes)
{
    add(w, "<label>%<select name=%>", tr(label), name);
    for (int i = 0; i < SCHEDULE_REFRESH_COUNT; i++) {
        const int each = SCHEDULE_REFRESH_MIN[i];
        char value[8], text[16];
        snprintf(value, sizeof(value), "%d", each);
        snprintf(text, sizeof(text), each < 60 ? "%d min" : "%d h", each < 60 ? each : each / 60);
        option(w, value, text, each == minutes);
    }
    raw(w, "</select></label>");
}

// Adds the lists that put the pages in order. w: the page. order: the current
// one; any values, as it may be a wrong choice to correct. Returns: nothing (void).
static void page_order(writer_t *w, const page_order_t *order)
{
    add(w, "<h2>%</h2>", tr("Page Order"));
    for (int i = 0; i < PAGE_ORDER_COUNT; i++) {
        const char number[2] = {(char)('1' + i), '\0'};
        add(w, "<label>%<select name=page%>", number, number);
        for (int page = 0; page < PAGE_ORDER_COUNT; page++) {
            const char value[2] = {(char)('0' + page), '\0'};
            option(w, value, pages_title((page_t)page), order->page[i] == page);
        }
        raw(w, "</select></label>");
    }
    add(w, "<p>%</p>", tr("Choose each page once. The About page is always last."));
}

// Adds the language form. w: the page. Returns: nothing (void).
static void language_form(writer_t *w)
{
    add(w, "<h2>%</h2><form method=post><input type=hidden name=action value=language><select name=language aria-label=\"%\">",
        tr("Language"), tr("Language"));
    for (int i = 0; i < I18N_LANG_COUNT; i++) {
        option(w, i18n_lang_tag((i18n_lang_t)i), LANGUAGES[i], i == (int)i18n_language());
    }
    add(w, "</select><button>%</button></form>", tr("Save"));
}

// Adds the units, forecast, charts, page order and refresh form. w: the page. s: current settings. Returns: nothing (void).
static void settings_form(writer_t *w, const web_settings_t *s)
{
    add(w, "<form method=post><input type=hidden name=action value=settings><h2>%</h2>", tr("Units"));
    units(w, "Temperature", "temperature", PREFS_TEMPERATURE, TEMPERATURE, PREFS_TEMPERATURE_COUNT, (int)s->units.temperature);
    units(w, "Pressure", "pressure", PREFS_PRESSURE, PRESSURE, PREFS_PRESSURE_COUNT, (int)s->units.pressure);
    units(w, "Wind Speed", "speed", PREFS_SPEED, SPEED, PREFS_SPEED_COUNT, (int)s->units.speed);
    units(w, "Rainfall", "rain", PREFS_RAIN, RAIN, PREFS_RAIN_COUNT, (int)s->units.rain);

    add(w, "<h2>%</h2><select name=model aria-label=\"%\">", tr("Forecast Source"), tr("Forecast Source"));
    option(w, "", tr("Automatic (NWS, then Open-Meteo)"), s->model[0] == '\0');
    for (int i = 0; i < PREFS_MODEL_COUNT; i++) option(w, PREFS_MODELS[i], MODELS[i], strcmp(PREFS_MODELS[i], s->model) == 0);
    raw(w, "</select>");

    add(w, "<h2>%</h2>", tr("Charts"));
    for (int slot = 0; slot < CHARTS_MAX; slot++) {
        char number[12];
        snprintf(number, sizeof(number), "%d", slot + 1);
        add(w, "<label>%<select name=chart%>", number, number);
        option(w, "", tr("None"), slot >= s->charts.count);
        for (int kind = 0; kind < CHART_KINDS; kind++) {
            option(w, CHARTS[kind].id, tr(CHARTS[kind].title), slot < s->charts.count && s->charts.kind[slot] == kind);
        }
        raw(w, "</select></label>");
    }
    page_order(w, &s->pages);
    add(w, "<h2>%</h2>", tr("Screen Refresh"));
    refresh(w, "On battery, every", "refresh_battery", s->refresh.battery);
    add(w, "<p class='m e'>%</p>", tr("Refreshing more often drains the battery faster."));
    refresh(w, "On USB power, every", "refresh_usb", s->refresh.usb);
    add(w, "<p>%</p>", tr(DEVICE_TEXT_REFRESH));
    if (BOARD_HAS_ALWAYS_ON) {
        // This board can't tell that a wall charger is connected, so the user says.
        add(w, "<label>%<select name=always_on>", tr("Always On (Wall Charger)"));
        option(w, "0", tr("Off"), !s->always_on);
        option(w, "1", tr("On"), s->always_on);
        add(w, "</select></label><p>%</p>", tr("Leave this off on battery. When it's on, the screen updates as on USB power and Wi-Fi stays on."));
    }
    add(w, "<button>%</button></form>", tr("Save"));
}

// Adds the Wi-Fi and SenseCAP station forms, or over plain HTTP a link to them. w: the page. page: what to show. Returns: nothing (void).
static void private_forms(writer_t *w, const web_page_t *page)
{
    add(w, "<h2>%</h2>", page->secure ? "Wi-Fi" : tr("Wi-Fi and SenseCAP Station"));
    if (!page->secure) {
        add(w, "<p>%</p><p><a href=\"https://%/\">https://%/</a></p>",
            tr("These can only be changed over HTTPS. Your browser will warn about the certificate, because the device "
               "made it itself."), page->address, page->address);
        return;
    }
    add(w, "<form method=post><input type=hidden name=action value=wifi>"
           "<label>%<input name=ssid value=\"%\" maxlength=32 required autocapitalize=none autocomplete=off></label>",
        tr("Wi-Fi Network Name (SSID)"), page->ssid);
    add(w, "<label>%<input name=password type=password maxlength=63 autocomplete=off></label><p>%</p><button>%</button></form>",
        tr("Wi-Fi Password"), tr("Leave the password empty for an open network."), tr("Connect"));

    add(w, "<h2>%</h2><form method=post><input type=hidden name=action value=station>"
           "<label>%<input name=eui value=\"%\" maxlength=16 pattern='[0-9A-Fa-f]{16}' required autocapitalize=characters autocomplete=off></label>",
        tr("SenseCAP Station"), tr("SenseCAP Device EUI"), page->device_eui);
    add(w, "<label>%<input name=app_id value=\"%\" maxlength=63 required autocapitalize=none autocomplete=off></label>",
        tr("SenseCAP Application ID"), page->api_id);
    add(w, "<label>%<input name=api_key type=password maxlength=127 autocomplete=off></label><p>%</p><button>%</button></form>",
        tr("SenseCAP API Key"),
        tr("Leave the API key empty to keep the current one. These details are saved only if SenseCAP accepts them."),
        tr("Check and Save"));
}

// Adds the setup form, everything at once. w: the page. page: what to show. Returns: nothing (void).
static void setup_form(writer_t *w, const web_page_t *page)
{
    const web_networks_t *const networks = page->networks;
    const bool any = networks != NULL && networks->count > 0, listed = any && web_networks_has(networks, page->ssid);
    // The Return key presses a form's first button. The unseen one makes that
    // "Connect and Save" rather than "Scan Again".
    raw(w, "<form method=post><input type=hidden name=action value=setup>"
           "<button tabindex=-1 aria-hidden=true style='position:absolute;left:-99rem;width:1px'></button><h2>Wi-Fi</h2>");
    add(w, "<label>%<select name=network>", tr("Nearby Networks"));
    option(w, "", any ? tr("Choose a network") : tr("No networks found"), !listed);
    for (int i = 0; any && i < networks->count; i++) {
        option(w, networks->name[i], networks->name[i], listed && strcmp(networks->name[i], page->ssid) == 0);
    }
    // It skips the browser's checks, as the rest needn't be filled in yet.
    add(w, "</select></label><button name=rescan value=1 formnovalidate>%</button><p>%</p>", tr("Scan Again"),
        tr("The device can only join 2.4 GHz networks."));
    add(w, "<label>%<input name=ssid value=\"%\" maxlength=32 autocapitalize=none autocomplete=off></label>",
        tr("Or type a network name, which is used instead of the list"), listed ? "" : page->ssid);
    add(w, "<label>%<input name=password type=password value=\"%\" maxlength=63 autocomplete=off></label><p>%</p>",
        tr("Wi-Fi Password"), page->password, tr("Leave the password empty for an open network."));
    add(w, "<h2>%</h2>"
           "<label>%<input name=eui value=\"%\" maxlength=16 pattern='[0-9A-Fa-f]{16}' required autocapitalize=characters autocomplete=off></label>",
        tr("SenseCAP Station"), tr("SenseCAP Device EUI"), page->device_eui);
    add(w, "<label>%<input name=app_id value=\"%\" maxlength=63 required autocapitalize=none autocomplete=off></label>",
        tr("SenseCAP Application ID"), page->api_id);
    add(w, "<label>%<input name=api_key type=password value=\"%\" maxlength=127 autocomplete=off", tr("SenseCAP API Key"), page->api_key);
    raw(w, page->has_key ? "></label>" : " required></label>");
    page_order(w, &page->settings.pages);
    add(w, "<p>%</p><button>%</button></form>",
        page->has_key ? tr("Leave the API key empty to keep the current one. These details are saved only if SenseCAP accepts them.")
                      : tr("These details are saved only if the device can join the network and SenseCAP accepts them."),
        tr("Connect and Save"));
}

// See web_page.h.
size_t web_page_render(const web_page_t *page, char *out, size_t size)
{
    // Attributes shared by both PIN fields.
    static const char PIN_FIELD[] = "inputmode=numeric pattern='[0-9]{4}' maxlength=4 required autocomplete=off";
    writer_t w = {.out = out, .size = size};
    // Browsers may translate a page back out of the language just chosen, so ask
    // them not to. English stays translatable, for languages this doesn't have.
    const bool chosen = i18n_language() != I18N_EN;
    add(&w, chosen ? "<!doctype html><html lang=\"%\" translate=no>" : "<!doctype html><html lang=\"%\">",
        i18n_lang_tag(i18n_language()));
    raw(&w, HEAD);
    if (chosen) raw(&w, "<meta name=google content=notranslate>");
    if (page->setup == WEB_SETUP_WORKING) raw(&w, "<meta http-equiv=refresh content='4;url=/'>");
    raw(&w, "<title>SenseCAP Weather</title><h1>SenseCAP Weather</h1>");
    if (page->message != NULL) add(&w, page->error ? "<p class='m e' role=alert>%</p>" : "<p class=m role=status>%</p>", page->message);
    if (!page->signed_in) {
        raw(&w, "<form method=post><input type=hidden name=action value=login><label>PIN<input type=password name=pin autofocus ");
        raw(&w, PIN_FIELD);
        add(&w, "></label><p>%</p><button>%</button></form>",
            page->setup != WEB_SETUP_OFF ? tr("The PIN is on the device's screen.")
                                         : tr("The PIN is on the device's About page, unless you have set your own."),
            tr("Sign In"));
        if (!page->secure && page->setup == WEB_SETUP_OFF) add(&w, "<p><a href=\"https://%/\">https://%/</a></p>", page->address, page->address);
    } else if (page->setup != WEB_SETUP_OFF) {
        if (page->setup == WEB_SETUP_ASK) setup_form(&w, page);
    } else {
        language_form(&w);
        add(&w, "<p><a href=/screen.bmp>%</a></p>", tr("Show what's on the device's screen"));
        settings_form(&w, &page->settings);
        private_forms(&w, page);
        add(&w, "<h2>PIN</h2><form method=post><input type=hidden name=action value=pin><label>%<input name=pin ",
            tr("New PIN (4 digits)"));
        raw(&w, PIN_FIELD);
        add(&w, "></label><button>%</button></form>", tr("Save"));
    }
    add(&w, "<p><a href=/licenses.txt>%</a></p>", tr("Third-Party Software"));
    return w.length < size ? w.length : 0;
}
