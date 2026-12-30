// seeed_studio/shared/device_web/ui/web_page.c
// Purpose:
//   Implementation of ui/web_page.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "ui/web_page.h"

#include <string.h>

#include "format/i18n.h"

// Each language's name in itself, in i18n_lang_t order, so anyone can find theirs.
static const char *const LANGUAGES[] = {"English", "Fran\303\247ais", "Deutsch", "Espa\xC3\xB1ol", "Italiano",
                                        "Nederlands", "Portugu\xC3\xAAs (Brasil)", "Portugu\xC3\xAAs (Portugal)",
#ifdef I18N_CHINESE
                                        "\347\256\200\344\275\223\344\270\255\346\226\207",
#endif
};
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

// Adds the language form. w: the page. Returns: nothing (void).
static void language_form(html_t *w)
{
    html_add(w, "<h2>%</h2><form method=post><input type=hidden name=action value=language><select name=language aria-label=\"%\">",
        tr("Language"), tr("Language"));
    for (int i = 0; i < I18N_LANG_COUNT; i++) {
        html_option(w, i18n_lang_tag((i18n_lang_t)i), LANGUAGES[i], i == (int)i18n_language());
    }
    html_add(w, "</select><button>%</button></form>", tr("Save"));
}

// Adds the Wi-Fi and SenseCAP station forms, or over plain HTTP a link to them. w: the page. page: what to show. Returns: nothing (void).
static void private_forms(html_t *w, const web_page_t *page)
{
    html_add(w, "<h2>%</h2>", page->secure ? "Wi-Fi" : tr("Wi-Fi and SenseCAP Station"));
    if (!page->secure) {
        html_add(w, "<p>%</p><p><a href=\"https://%/\">https://%/</a></p>",
            tr("These can only be changed over HTTPS. Your browser will warn about the certificate, because the device "
               "made it itself."), page->address, page->address);
        return;
    }
    html_add(w, "<form method=post><input type=hidden name=action value=wifi>"
           "<label>%<input name=ssid value=\"%\" maxlength=32 required autocapitalize=none autocomplete=off></label>",
        tr("Wi-Fi Network Name (SSID)"), page->ssid);
    html_add(w, "<label>%<input name=password type=password maxlength=63 autocomplete=off></label><p>%</p><button>%</button></form>",
        tr("Wi-Fi Password"), tr("Leave the password empty for an open network."), tr("Connect"));

    html_add(w, "<h2>%</h2><form method=post><input type=hidden name=action value=station>"
           "<label>%<input name=eui value=\"%\" maxlength=16 pattern='[0-9A-Fa-f]{16}' required autocapitalize=characters autocomplete=off></label>",
        tr("SenseCAP Station"), tr("SenseCAP Device EUI"), page->device_eui);
    html_add(w, "<label>%<input name=app_id value=\"%\" maxlength=63 required autocapitalize=none autocomplete=off></label>",
        tr("SenseCAP Application ID"), page->api_id);
    html_add(w, "<label>%<input name=api_key type=password maxlength=127 autocomplete=off></label><p>%</p><button>%</button></form>",
        tr("SenseCAP API Key"),
        tr("Leave the API key empty to keep the current one. These details are saved only if SenseCAP accepts them."),
        tr("Check and Save"));
}

// Adds the setup form, everything at once. w: the page. page: what to show. Returns: nothing (void).
static void setup_form(html_t *w, const web_page_t *page)
{
    const web_networks_t *const networks = page->networks;
    const bool any = networks != NULL && networks->count > 0, listed = any && web_networks_has(networks, page->ssid);
    // The Return key presses a form's first button. The unseen one makes that
    // "Connect and Save" rather than "Scan Again".
    html_raw(w, "<form method=post><input type=hidden name=action value=setup>"
           "<button tabindex=-1 aria-hidden=true style='position:absolute;left:-99rem;width:1px'></button><h2>Wi-Fi</h2>");
    html_add(w, "<label>%<select name=network>", tr("Nearby Networks"));
    html_option(w, "", any ? tr("Choose a network") : tr("No networks found"), !listed);
    for (int i = 0; any && i < networks->count; i++) {
        html_option(w, networks->name[i], networks->name[i], listed && strcmp(networks->name[i], page->ssid) == 0);
    }
    // It skips the browser's checks, as the rest needn't be filled in yet.
    html_add(w, "</select></label><button name=rescan value=1 formnovalidate>%</button><p>%</p>", tr("Scan Again"),
        tr("The device can only join 2.4 GHz networks."));
    html_add(w, "<label>%<input name=ssid value=\"%\" maxlength=32 autocapitalize=none autocomplete=off></label>",
        tr("Or type a network name, which is used instead of the list"), listed ? "" : page->ssid);
    html_add(w, "<label>%<input name=password type=password value=\"%\" maxlength=63 autocomplete=off></label><p>%</p>",
        tr("Wi-Fi Password"), page->password, tr("Leave the password empty for an open network."));
    html_add(w, "<h2>%</h2>"
           "<label>%<input name=eui value=\"%\" maxlength=16 pattern='[0-9A-Fa-f]{16}' required autocapitalize=characters autocomplete=off></label>",
        tr("SenseCAP Station"), tr("SenseCAP Device EUI"), page->device_eui);
    html_add(w, "<label>%<input name=app_id value=\"%\" maxlength=63 required autocapitalize=none autocomplete=off></label>",
        tr("SenseCAP Application ID"), page->api_id);
    html_add(w, "<label>%<input name=api_key type=password value=\"%\" maxlength=127 autocomplete=off", tr("SenseCAP API Key"), page->api_key);
    html_raw(w, page->has_key ? "></label>" : " required></label>");
    if (page->setup_part.write != NULL) page->setup_part.write(w, page->setup_part.context);
    html_add(w, "<p>%</p><button>%</button></form>",
        page->has_key ? tr("Leave the API key empty to keep the current one. These details are saved only if SenseCAP accepts them.")
                      : tr("These details are saved only if the device can join the network and SenseCAP accepts them."),
        tr("Connect and Save"));
}

// See web_page.h.
size_t web_page_render(const web_page_t *page, char *out, size_t size)
{
    // Attributes shared by both PIN fields.
    static const char PIN_FIELD[] = "inputmode=numeric pattern='[0-9]{4}' maxlength=4 required autocomplete=off";
    html_t w = {.out = out, .size = size};
    // Browsers may translate a page back out of the language just chosen, so ask
    // them not to. English stays translatable, for languages this doesn't have.
    const bool chosen = i18n_language() != I18N_EN;
    html_add(&w, chosen ? "<!doctype html><html lang=\"%\" translate=no>" : "<!doctype html><html lang=\"%\">",
        i18n_lang_tag(i18n_language()));
    html_raw(&w, HEAD);
    if (chosen) html_raw(&w, "<meta name=google content=notranslate>");
    if (page->setup == WEB_SETUP_WORKING) html_raw(&w, "<meta http-equiv=refresh content='4;url=/'>");
    html_raw(&w, "<title>SenseCAP Weather</title><h1>SenseCAP Weather</h1>");
    if (page->message != NULL) html_add(&w, page->error ? "<p class='m e' role=alert>%</p>" : "<p class=m role=status>%</p>", page->message);
    if (!page->signed_in) {
        html_raw(&w, "<form method=post><input type=hidden name=action value=login><label>PIN<input type=password name=pin autofocus ");
        html_raw(&w, PIN_FIELD);
        html_add(&w, "></label><p>%</p><button>%</button></form>",
            page->setup != WEB_SETUP_OFF ? tr("The PIN is on the device's screen.")
                                         : tr("The PIN is on the device's About page, unless you have set your own."),
            tr("Sign In"));
        if (!page->secure && page->setup == WEB_SETUP_OFF) html_add(&w, "<p><a href=\"https://%/\">https://%/</a></p>", page->address, page->address);
    } else if (page->setup != WEB_SETUP_OFF) {
        if (page->setup == WEB_SETUP_ASK) setup_form(&w, page);
    } else {
        language_form(&w);
        if (page->picture) html_add(&w, "<p><a href=/screen.bmp>%</a></p>", tr("Show what's on the device's screen"));
        html_raw(&w, "<form method=post><input type=hidden name=action value=settings>");
        page->settings.write(&w, page->settings.context);
        html_add(&w, "<button>%</button></form>", tr("Save"));
        private_forms(&w, page);
        html_add(&w, "<h2>PIN</h2><form method=post><input type=hidden name=action value=pin><label>%<input name=pin ",
            tr("New PIN (4 digits)"));
        html_raw(&w, PIN_FIELD);
        html_add(&w, "></label><button>%</button></form>", tr("Save"));
    }
    html_add(&w, "<p><a href=/licenses.txt>%</a></p>", tr("Third-Party Software"));
    return w.length < size ? w.length : 0;
}
