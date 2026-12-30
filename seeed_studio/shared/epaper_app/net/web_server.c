// seeed_studio/shared/epaper_app/net/web_server.c
// Purpose:
//   Implementation of net/web_server.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "net/web_server.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_https_server.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "format/i18n.h"
#include "format/unit_preferences.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "net/certificate.h"
#include "net/wifi.h"
#include "storage/credentials_store.h"
#include "storage/language_store.h"
#include "storage/settings.h"
#include "ui/gfx.h"
#include "ui/web_page.h"

// Log tag.
static const char *TAG = "web_server";
// Longest form accepted, bytes.
#define BODY_MAX 1536
// Connections each server keeps open. The two servers and the device's own
// requests share CONFIG_LWIP_MAX_SOCKETS.
#define CONNECTIONS 3
// How long a sign-in lasts without use, seconds.
#define SESSION_S (10 * 60)
// The same for the setup page, where people go looking for what to enter.
#define SETUP_SESSION_S (60 * 60)
// Bytes of randomness in a session token, and its length as text with the NUL.
#define TOKEN_BYTES 16
#define TOKEN_TEXT (2 * TOKEN_BYTES + 1)
// Stack of the HTTPS server's task, bytes. Checking a station makes a TLS request from it.
#define HTTPS_STACK 16384
// Wait before trying again after a server couldn't be started, seconds.
#define RETRY_S 60
// Any clock before this, 2025-01-01 UTC, has never been set.
#define EARLIEST_TIME 1735689600

// Why a station's details weren't saved (English, translated when shown).
#define REFUSED "SenseCAP did not accept these details, so nothing was changed. Check all three."
#define UNREACHABLE "Could not reach SenseCAP to check these details, so nothing was changed."

// A signed-in browser. The newest sign-in replaces the one before.
typedef struct {
    char token[TOKEN_TEXT]; // the cookie's value, or "" if nobody is signed in
    int64_t expires;        // seconds since start-up
} session_t;

// The servers; NULL while off.
static httpd_handle_t s_http, s_https;
// The address and renewal time of the certificate HTTPS is using.
static uint32_t s_https_address;
static int64_t s_https_renew;
// When to try again after a failure, seconds since start-up.
static int64_t s_retry;

// Guards everything below, which the servers' tasks and the main task share.
static SemaphoreHandle_t s_lock;
// Sign-ins: [0] over HTTP, [1] over HTTPS. Separate, so that a cookie overheard
// on HTTP is no use on HTTPS, where Wi-Fi can be changed.
static session_t s_sessions[2];
// Wrong PINs in a row, and until when to refuse more, seconds since start-up.
static unsigned s_failures;
static int64_t s_refuse_until;
// WEB_CHANGED_ bits not yet taken, and the network that goes with WEB_CHANGED_WIFI.
static unsigned s_changes;
static web_wifi_t s_wifi;
// The network that couldn't be joined, or "".
static char s_wifi_failed[WEB_SSID_MAX + 1];
// What's on the panel, GFX_BYTES in PSRAM; NULL until something has been shown.
static uint8_t *s_screen;

// The setup page: the device's address, or NULL while the settings page is
// served; its progress; the details to try; whether the main task has yet to
// take them; and what became of the last ones.
static const char *s_setup_address;
static web_setup_t s_setup;
static web_setup_details_t s_details;
static bool s_details_new, s_tried_any;
static web_tried_t s_tried;
// What was last typed on the setup page, right or wrong, to show again, and
// whether anything was. Used only by the HTTP server's task, like s_networks:
// the networks found nearby.
static web_setup_details_t s_typed;
static bool s_typed_any;
static web_networks_t s_networks;

// Creates s_lock if necessary. Main task only. Takes no arguments. Returns: false without memory.
static bool ensure_lock(void)
{
    if (s_lock == NULL) s_lock = xSemaphoreCreateMutex();
    return s_lock != NULL;
}

// Seconds since start-up. Takes no arguments. Returns: that.
static int64_t uptime(void)
{
    return esp_timer_get_time() / 1000000;
}

// Compares two strings in a time that depends only on b's length.
// a, b: NUL-terminated. Returns: true if they're the same.
static bool same(const char *a, const char *b)
{
    const size_t length = strlen(b);
    if (strlen(a) != length) return false;
    unsigned char difference = 0;
    for (size_t i = 0; i < length; i++) difference |= (unsigned char)(a[i] ^ b[i]);
    return difference == 0;
}

// The session cookie's name. Neither name contains the other. secure: over HTTPS. Returns: a string literal.
static const char *cookie_name(bool secure)
{
    return secure ? "secure" : "plain";
}

// How long a sign-in lasts without use. Takes no arguments. Returns: seconds.
static int64_t session_length(void)
{
    return s_setup_address != NULL ? SETUP_SESSION_S : SESSION_S;
}

// Whether a request comes from a signed-in browser, whose sign-in it extends.
// request: the request. secure: over HTTPS. Returns: true if so.
static bool signed_in(httpd_req_t *request, bool secure)
{
    char token[TOKEN_TEXT];
    size_t size = sizeof(token);
    if (httpd_req_get_cookie_val(request, cookie_name(secure), token, &size) != ESP_OK) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    session_t *session = &s_sessions[secure];
    const bool ok = session->token[0] != '\0' && uptime() < session->expires && same(token, session->token);
    if (ok) session->expires = uptime() + session_length();
    xSemaphoreGive(s_lock);
    return ok;
}

// Checks a PIN and starts a session if it's right.
// pin: what was typed. secure: over HTTPS. cookie/size: receives the
// Set-Cookie header if it's right. message/message_size: receives the
// translated reason if not. Returns: true if it's right.
static bool sign_in(const char *pin, bool secure, char *cookie, size_t size, char *message, size_t message_size)
{
    char expected[WEB_PIN_DIGITS + 1];
    bool own;
    const bool known = settings_pin(expected, &own) == ESP_OK;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    const int64_t now = uptime();
    const bool refused = now < s_refuse_until;
    const bool ok = !refused && known && same(pin, expected);
    if (ok) {
        uint8_t random[TOKEN_BYTES];
        session_t *session = &s_sessions[secure];
        esp_fill_random(random, sizeof(random));
        for (int i = 0; i < TOKEN_BYTES; i++) snprintf(session->token + 2 * i, 3, "%02x", random[i]);
        session->expires = now + session_length();
        s_failures = 0;
        snprintf(cookie, size, "%s=%s; Path=/; HttpOnly; SameSite=Strict%s", cookie_name(secure), session->token,
                 secure ? "; Secure" : "");
    } else if (!refused) {
        s_failures++;
        s_refuse_until = now + web_pin_wait_s(s_failures);
    }
    const int minutes = (int)((s_refuse_until - now + 59) / 60);
    xSemaphoreGive(s_lock);
    if (!ok && minutes > 0) snprintf(message, message_size, tr("Too many wrong PINs. Try again in %d min."), minutes);
    else if (!ok) snprintf(message, message_size, "%s", tr("Wrong PIN."));
    return ok;
}

// Adds to the changes waiting for the main task. bits: WEB_CHANGED_ bits.
// wifi: the network for WEB_CHANGED_WIFI, else NULL. Returns: nothing (void).
static void changed(unsigned bits, const web_wifi_t *wifi)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_changes |= bits;
    if (wifi != NULL) s_wifi = *wifi;
    xSemaphoreGive(s_lock);
}

// Reads the current settings. out: receives them. Returns: nothing (void).
static void load(web_settings_t *out)
{
    memset(out, 0, sizeof(*out));
    out->units = unit_preferences_get();
    settings_forecast_model(out->model, sizeof(out->model));
    settings_charts(&out->charts);
    settings_refresh(&out->refresh);
    settings_page_order(&out->pages);
    out->always_on = settings_always_on();
}

// Checks a station's details with SenseCAP and saves them if it accepts them.
// Takes up to 15 seconds or so. body: the form.
// outcome: receives the translated outcome, not to be freed. Returns: true if they were saved.
static bool change_station(const char *body, const char **outcome)
{
    sensecap_credentials_t before = {0}, after;
    bool saved = false;
    credentials_store_load(&before);
    after = before;
    if (!web_form_station(body, &after)) {
        *outcome = tr("Enter a device EUI of 16 digits and letters A to F, an Application ID and an API key.");
    } else {
        switch (station_check_and_save(&after)) {
        case STATION_REFUSED: *outcome = tr(REFUSED); break;
        case STATION_UNREACHABLE: *outcome = tr(UNREACHABLE); break;
        case STATION_NOT_STORED: *outcome = tr("Could not save the settings."); break;
        case STATION_SAVED:
            saved = true;
            *outcome = tr("SenseCAP accepted these details and they are saved. The device is restarting: this page will be "
                          "back in about two minutes.");
            break;
        }
    }
    ESP_LOGI(TAG, "station details %s; stack left %u", saved ? "saved" : "not saved", (unsigned)uxTaskGetStackHighWaterMark(NULL));
    memset(&before, 0, sizeof(before));
    memset(&after, 0, sizeof(after));
    return saved;
}

// Reads the setup form, then scans for networks if that's the button pressed,
// or hands the details to the main task. body: the form.
// message/size: receives the translated problem, if any. Returns: true if it was done.
static bool act_setup(const char *body, char *message, size_t size)
{
    web_setup_details_t details = {0};
    char action[16], rescan[4];
    const char *problem = NULL;
    web_form_value(body, "action", action, sizeof(action));
    if (strcmp(action, "setup") != 0) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    const bool busy = s_setup != WEB_SETUP_ASK;
    xSemaphoreGive(s_lock);
    if (busy) return true; // sent twice; the page says how it's going

    web_form_network(body, s_typed.wifi.ssid);
    web_form_value(body, "password", s_typed.wifi.password, sizeof(s_typed.wifi.password));
    web_form_value(body, "eui", s_typed.station.device_eui, sizeof(s_typed.station.device_eui));
    web_form_value(body, "app_id", s_typed.station.api_id, sizeof(s_typed.station.api_id));
    web_form_value(body, "api_key", s_typed.station.api_key, sizeof(s_typed.station.api_key));
    for (int i = 0; i < PAGE_ORDER_COUNT; i++) {
        char key[8], value[2];
        snprintf(key, sizeof(key), "page%d", i + 1);
        web_form_value(body, key, value, sizeof(value));
        s_typed.pages.page[i] = (uint8_t)(value[0] - '0');
    }
    s_typed_any = true;
    // The main task only uses the radio once it has details to try, so it's free here.
    if (web_form_value(body, "rescan", rescan, sizeof(rescan))) {
        web_networks_t found = {0};
        if (wifi_scan(web_networks_found, &found)) {
            s_networks = found;
            return true;
        }
        snprintf(message, size, "%s", tr("Could not scan for networks. Try again."));
        return false;
    }

    details.wifi = s_typed.wifi;
    credentials_store_load(&details.station); // an empty key keeps the saved one
    // Read again only to tell a password that's too long from an empty one.
    if (!web_form_value(body, "password", details.wifi.password, sizeof(details.wifi.password)) ||
        !web_wifi_valid(details.wifi.ssid, details.wifi.password)) {
        problem = tr("Enter a network name, and a password of 8 to 63 characters or none.");
    } else if (!web_form_station(body, &details.station)) {
        problem = tr("Enter a device EUI of 16 digits and letters A to F, an Application ID and an API key.");
    } else if (!web_form_pages(body, &details.pages)) {
        problem = tr("Choose each page once.");
    } else {
        xSemaphoreTake(s_lock, portMAX_DELAY);
        s_details = details;
        s_details_new = true;
        s_setup = WEB_SETUP_WORKING;
        xSemaphoreGive(s_lock);
    }
    memset(&details, 0, sizeof(details));
    if (problem != NULL) snprintf(message, size, "%s", problem);
    return problem == NULL;
}

// Writes the setup page's progress in words. message/size: receives it, or "".
// error: whether it's a problem. Returns: nothing (void). Call with s_lock held.
static void setup_message(char *message, size_t size, bool *error)
{
    *error = false;
    message[0] = '\0';
    if (s_setup == WEB_SETUP_WORKING) {
        snprintf(message, size, "%s", tr("Joining the network and checking your details with SenseCAP, which takes up to a minute. "
                                         "If this page stops loading, join the device's network again."));
    } else if (s_setup == WEB_SETUP_DONE) {
        snprintf(message, size, "%s", tr("The device is set up. It is restarting and will show your station in about two minutes. "
                                         "You can go back to your usual Wi-Fi network."));
    } else if (s_tried_any) {
        *error = true;
        if (s_tried == WEB_TRIED_NO_WIFI) snprintf(message, size, tr("Could not join %s."), s_details.wifi.ssid);
        else snprintf(message, size, "%s", s_tried == WEB_TRIED_REFUSED ? tr(REFUSED) : s_tried == WEB_TRIED_UNREACHABLE
                                           ? tr(UNREACHABLE) : tr("Could not save the settings."));
    }
}

// Carries out a signed-in browser's form. body: the form. secure: over HTTPS.
// message/size: receives the translated outcome. Returns: true if it was done.
static bool act(const char *body, bool secure, char *message, size_t size)
{
    char action[16];
    web_form_value(body, "action", action, sizeof(action));
    const char *outcome = tr("Could not save the settings.");
    bool ok = false;
    if (strcmp(action, "settings") == 0) {
        web_settings_t before, after;
        load(&before);
        after = before;
        if (!web_form_settings(body, &after)) {
            outcome = tr("Choose at least one chart.");
        } else if (!web_form_pages(body, &after.pages)) {
            outcome = tr("Choose each page once.");
        } else {
            const bool data = strcmp(before.model, after.model) != 0 || memcmp(&before.charts, &after.charts, sizeof(after.charts)) != 0;
            unit_preferences_set(&after.units);
            ok = settings_save_forecast_model(after.model) == ESP_OK && settings_save_charts(&after.charts) == ESP_OK &&
                 settings_save_refresh(&after.refresh) == ESP_OK && settings_save_page_order(&after.pages) == ESP_OK &&
                 settings_save_always_on(after.always_on) == ESP_OK;
            changed(data ? WEB_CHANGED_DATA : WEB_CHANGED_DISPLAY, NULL);
        }
    } else if (strcmp(action, "language") == 0) {
        i18n_lang_t language;
        if (web_form_language(body, &language) && language_store_save(language) == ESP_OK) {
            ok = true;
            i18n_set_language(language); // the answer is in it too
            changed(WEB_CHANGED_DISPLAY, NULL);
        }
    } else if (strcmp(action, "pin") == 0) {
        char pin[WEB_PIN_DIGITS + 1];
        if (!web_form_value(body, "pin", pin, sizeof(pin)) || !web_pin_valid(pin)) {
            outcome = tr("The PIN must be 4 digits.");
        } else if (settings_save_pin(pin) == ESP_OK) {
            ok = true;
            xSemaphoreTake(s_lock, portMAX_DELAY);
            s_sessions[!secure].token[0] = '\0'; // the other sign-in used the old PIN
            xSemaphoreGive(s_lock);
            changed(WEB_CHANGED_DISPLAY, NULL);
        }
    } else if (strcmp(action, "wifi") == 0 && secure) { // the page offers no such form over HTTP
        web_wifi_t wifi;
        const bool read = web_form_value(body, "ssid", wifi.ssid, sizeof(wifi.ssid)) &&
                          web_form_value(body, "password", wifi.password, sizeof(wifi.password));
        if (!read || !web_wifi_valid(wifi.ssid, wifi.password)) {
            outcome = tr("Enter a network name, and a password of 8 to 63 characters or none.");
        } else {
            changed(WEB_CHANGED_WIFI, &wifi);
            snprintf(message, size, tr("Connecting to %s. If that fails, the device goes back to its current network. "
                                       "Its address may change: see its About page."), wifi.ssid);
            return true;
        }
    }
    if (strcmp(action, "station") == 0 && secure) { // likewise only over HTTPS
        ok = change_station(body, &outcome);
        if (ok) changed(WEB_CHANGED_STATION, NULL);
    } else if (ok) {
        outcome = tr("Saved. The device's screen will update in a minute or two.");
    }
    snprintf(message, size, "%s", outcome);
    return ok;
}

// Reads a request's body. request: the request. body: BODY_MAX + 1 bytes;
// receives it, NUL-terminated. Returns: false if it's too long or cut off.
static bool read_body(httpd_req_t *request, char *body)
{
    size_t length = 0;
    if (request->content_len > BODY_MAX) return false;
    while (length < request->content_len) {
        int n = httpd_req_recv(request, body + length, request->content_len - length);
        if (n <= 0) return false; // closed, or too slow
        length += (size_t)n;
    }
    body[length] = '\0';
    return true;
}

// Sends the page. request: the request. page: what to show; its address,
// networks and settings are filled in here, and on the setup page the progress
// too, unless there's a message already. Returns: ESP_OK, or an error that
// makes the server close the connection.
static esp_err_t send_page(httpd_req_t *request, web_page_t *page)
{
    char address[16], ssid[WEB_SSID_MAX + 1], progress[320];
    web_wifi_t typed = {0};
    sensecap_credentials_t station = {0};
    credentials_store_load(&station);
    page->has_key = station.api_key[0] != '\0';
    memset(station.api_key, 0, sizeof(station.api_key)); // the saved one is never sent
    load(&page->settings);
    if (s_setup_address != NULL) {
        strlcpy(address, s_setup_address, sizeof(address));
        xSemaphoreTake(s_lock, portMAX_DELAY);
        page->setup = s_setup;
        if (page->signed_in) {
            if (s_typed_any) {
                typed = s_typed.wifi;
                station = s_typed.station;
                page->settings.pages = s_typed.pages;
            }
            page->networks = &s_networks;
            if (page->message == NULL) {
                setup_message(progress, sizeof(progress), &page->error);
                if (progress[0] != '\0') page->message = progress;
            }
        }
        xSemaphoreGive(s_lock);
        strcpy(ssid, typed.ssid);
    } else {
        wifi_address_text(wifi_address(), address);
        wifi_ssid(ssid);
    }
    page->address = address;
    page->ssid = ssid;
    page->password = typed.password;
    page->device_eui = station.device_eui;
    page->api_id = station.api_id;
    page->api_key = station.api_key;
    char *html = heap_caps_malloc(WEB_PAGE_MAX, MALLOC_CAP_SPIRAM);
    const size_t length = html != NULL ? web_page_render(page, html, WEB_PAGE_MAX) : 0;
    esp_err_t err;
    if (length == 0) {
        err = httpd_resp_send_500(request);
    } else {
        httpd_resp_set_type(request, "text/html; charset=utf-8");
        httpd_resp_set_hdr(request, "Cache-Control", "no-store");
        httpd_resp_set_hdr(request, "Referrer-Policy", "no-referrer");
        httpd_resp_set_hdr(request, "Content-Security-Policy",
                           "default-src 'none'; style-src 'unsafe-inline'; form-action 'self'; frame-ancestors 'none'; base-uri 'none'");
        err = httpd_resp_send(request, html, (ssize_t)length);
    }
    if (html != NULL) memset(html, 0, WEB_PAGE_MAX); // the setup page can hold a password
    free(html);
    memset(&typed, 0, sizeof(typed));
    memset(&station, 0, sizeof(station));
    return err;
}

// During setup, adopts the browser's language if the device has a translation
// for it, as pairing adopts the phone's. request: the request. Returns: nothing (void).
static void adopt_language(httpd_req_t *request)
{
    char accept[64];
    if (s_setup_address == NULL) return;
    // Longer lists are cut short, but the first language is all that counts.
    const esp_err_t err = httpd_req_get_hdr_value_str(request, "Accept-Language", accept, sizeof(accept));
    if (err != ESP_OK && err != ESP_ERR_HTTPD_RESULT_TRUNC) return;
    accept[strcspn(accept, ",; ")] = '\0';
    i18n_set_language(i18n_lang_from_tag(accept));
}

// Answers GET /. request: its user_ctx is non-NULL over HTTPS. Returns: as send_page().
static esp_err_t on_get(httpd_req_t *request)
{
    const bool secure = request->user_ctx != NULL;
    adopt_language(request);
    web_page_t page = {.signed_in = signed_in(request, secure), .secure = secure};
    char message[160], failed[WEB_SSID_MAX + 1];
    xSemaphoreTake(s_lock, portMAX_DELAY);
    strcpy(failed, s_wifi_failed);
    xSemaphoreGive(s_lock);
    if (page.signed_in && failed[0] != '\0') {
        snprintf(message, sizeof(message), tr("Could not join %s."), failed);
        page.message = message;
        page.error = true;
    }
    return send_page(request, &page);
}

// Answers POST /: every form. request: as for on_get(). Returns: as send_page().
static esp_err_t on_post(httpd_req_t *request)
{
    const bool secure = request->user_ctx != NULL;
    char message[320] = "", cookie[128], action[16], pin[8];
    char *body = malloc(BODY_MAX + 1);
    if (body == NULL) return httpd_resp_send_500(request);
    if (!read_body(request, body)) {
        free(body);
        httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, NULL);
        return ESP_FAIL;
    }
    adopt_language(request);
    web_page_t page = {.secure = secure, .message = message};
    if (web_form_value(body, "action", action, sizeof(action)) && strcmp(action, "login") == 0) {
        web_form_value(body, "pin", pin, sizeof(pin));
        page.signed_in = sign_in(pin, secure, cookie, sizeof(cookie), message, sizeof(message));
        page.error = !page.signed_in;
        if (page.signed_in) httpd_resp_set_hdr(request, "Set-Cookie", cookie);
    } else if (signed_in(request, secure)) {
        page.signed_in = true;
        page.error = !(s_setup_address != NULL ? act_setup(body, message, sizeof(message))
                                               : act(body, secure, message, sizeof(message)));
    } // otherwise the sign-in has expired: ask for the PIN again
    memset(body, 0, BODY_MAX + 1); // it may hold a password
    free(body);
    if (message[0] == '\0') page.message = NULL;
    return send_page(request, &page);
}

// Answers GET /screen.bmp with what's on the panel, once signed in.
// request: as for on_get(). Returns: as send_page().
static esp_err_t on_screen(httpd_req_t *request)
{
    if (!signed_in(request, request->user_ctx != NULL)) {
        httpd_resp_set_status(request, "303 See Other");
        httpd_resp_set_hdr(request, "Location", "/");
        return httpd_resp_send(request, NULL, 0);
    }
    // Sent from a copy, so that a slow browser can't hold up the main task.
    uint8_t *file = heap_caps_malloc(GFX_BMP_HEADER + GFX_BYTES, MALLOC_CAP_SPIRAM);
    if (file == NULL) return httpd_resp_send_500(request);
    gfx_bmp_header(file);
    xSemaphoreTake(s_lock, portMAX_DELAY);
    const bool shown = s_screen != NULL;
    if (shown) memcpy(file + GFX_BMP_HEADER, s_screen, GFX_BYTES);
    xSemaphoreGive(s_lock);
    esp_err_t err;
    if (shown) {
        httpd_resp_set_type(request, "image/bmp");
        httpd_resp_set_hdr(request, "Cache-Control", "no-store");
        err = httpd_resp_send(request, (const char *)file, GFX_BMP_HEADER + GFX_BYTES);
    } else {
        err = httpd_resp_send_404(request);
    }
    free(file);
    return err;
}

// Answers GET /licenses.txt with the third-party licences. Needs no sign-in.
// request: the request. Returns: as send_page().
static esp_err_t on_licenses(httpd_req_t *request)
{
    // ../THIRD_PARTY_LICENSES.txt, embedded with a NUL at the end.
    extern const char licenses[] asm("_binary_THIRD_PARTY_LICENSES_txt_start");
    httpd_resp_set_type(request, "text/plain; charset=utf-8");
    return httpd_resp_sendstr(request, licenses);
}

// Whether a request is an Apple device checking for internet access.
// request: the request. Returns: true if so.
static bool apple_check(httpd_req_t *request)
{
    char agent[64] = "";
    httpd_req_get_hdr_value_str(request, "User-Agent", agent, sizeof(agent)); // cut short if it's longer
    return strncmp(agent, "CaptiveNetworkSupport", 21) == 0 || strcmp(request->uri, "/hotspot-detect.html") == 0;
}

// Sends a browser that asked for anything else to the setup page. Phones ask for
// a page of their maker's to see whether a network has internet access, and
// show the one they're sent to. Apple devices show it in a window that closes
// for good when the user goes to another app, such as to copy an API key. So
// they get the answer they hope for, and the page is opened in the browser instead. request, error: the request and why it's here. Returns: ESP_OK or the error.
static esp_err_t on_elsewhere(httpd_req_t *request, httpd_err_code_t error)
{
    (void)error;
    char location[32];
    if (apple_check(request)) {
        httpd_resp_set_status(request, "200 OK");
        httpd_resp_set_type(request, "text/html");
        httpd_resp_set_hdr(request, "Cache-Control", "no-store");
        return httpd_resp_sendstr(request, "<HTML><HEAD><TITLE>Success</TITLE></HEAD><BODY>Success</BODY></HTML>");
    }
    snprintf(location, sizeof(location), "http://%s/", s_setup_address);
    httpd_resp_set_status(request, "302 Found");
    httpd_resp_set_hdr(request, "Location", location);
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    return httpd_resp_send(request, NULL, 0);
}

// Adds the page to a server. server: running. secure: it's the HTTPS one. Returns: nothing (void).
static void add_handlers(httpd_handle_t server, bool secure)
{
    void *const context = secure ? (void *)1 : NULL;
    const httpd_uri_t get = {.uri = "/", .method = HTTP_GET, .handler = on_get, .user_ctx = context};
    const httpd_uri_t post = {.uri = "/", .method = HTTP_POST, .handler = on_post, .user_ctx = context};
    const httpd_uri_t screen = {.uri = "/screen.bmp", .method = HTTP_GET, .handler = on_screen, .user_ctx = context};
    const httpd_uri_t licenses = {.uri = "/licenses.txt", .method = HTTP_GET, .handler = on_licenses};
    ESP_ERROR_CHECK_WITHOUT_ABORT(httpd_register_uri_handler(server, &licenses));
    ESP_ERROR_CHECK_WITHOUT_ABORT(httpd_register_uri_handler(server, &screen));
    ESP_ERROR_CHECK_WITHOUT_ABORT(httpd_register_uri_handler(server, &get));
    ESP_ERROR_CHECK_WITHOUT_ABORT(httpd_register_uri_handler(server, &post));
}

// Starts the HTTP server. Takes no arguments. Returns: ESP_OK or the error.
static esp_err_t start_http(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = 8192;
    config.max_open_sockets = CONNECTIONS;
    config.lru_purge_enable = true;
    esp_err_t err = httpd_start(&s_http, &config);
    if (err == ESP_OK) add_handlers(s_http, false);
    else s_http = NULL;
    return err;
}

// Starts the HTTPS server with the right certificate. address: the device's.
// now: Unix seconds. Returns: ESP_OK or the error.
static esp_err_t start_https(uint32_t address, time_t now)
{
    certificate_t *certificate = malloc(sizeof(*certificate));
    if (certificate == NULL) return ESP_ERR_NO_MEM;
    esp_err_t err = certificate_get(address, now, certificate);
    if (err == ESP_OK) {
        httpd_ssl_config_t config = HTTPD_SSL_CONFIG_DEFAULT();
        config.httpd.stack_size = HTTPS_STACK;
        config.httpd.max_open_sockets = CONNECTIONS;
        config.servercert = certificate->der;
        config.servercert_len = certificate->length;
        config.prvtkey_pem = certificate->key; // DER is accepted too
        config.prvtkey_len = certificate->key_length;
        err = httpd_ssl_start(&s_https, &config); // copies both
        if (err != ESP_OK) s_https = NULL;
    }
    if (err == ESP_OK) {
        add_handlers(s_https, true);
        s_https_address = address;
        s_https_renew = certificate->renew;
    }
    memset(certificate, 0, sizeof(*certificate));
    free(certificate);
    return err;
}

// Stops the HTTPS server if it's on. Takes no arguments. Returns: nothing (void).
static void stop_https(void)
{
    if (s_https != NULL) httpd_ssl_stop(s_https);
    s_https = NULL;
}

// See web_server.h.
void web_server_service(void)
{
    const uint32_t address = wifi_address();
    const time_t now = time(NULL);
    if (address == 0) return; // keep them for when the connection comes back
    if (s_https != NULL && (address != s_https_address || now >= s_https_renew)) stop_https();
    if ((s_http != NULL && s_https != NULL) || uptime() < s_retry) return;
    if (!ensure_lock()) return;

    // Make up the first PIN here, before several tasks can ask for it at once.
    char pin[WEB_PIN_DIGITS + 1];
    bool own;
    esp_err_t err = settings_pin(pin, &own);
    if (err == ESP_OK && s_http == NULL) err = start_http();
    if (err == ESP_OK && s_https == NULL && now >= EARLIEST_TIME) err = start_https(address, now);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "can't start: %s", esp_err_to_name(err));
        s_retry = uptime() + RETRY_S;
    } else if (s_https != NULL) {
        ESP_LOGI(TAG, "running; internal memory free %u, lowest %u", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
    }
}

// See web_server.h.
esp_err_t web_server_start_setup(const char *address, const web_networks_t *networks)
{
    char pin[WEB_PIN_DIGITS + 1];
    bool own;
    if (!ensure_lock()) return ESP_ERR_NO_MEM;
    s_setup_address = address;
    s_networks = *networks;
    s_setup = WEB_SETUP_ASK;
    esp_err_t err = settings_pin(pin, &own); // made up here if there is none
    if (err == ESP_OK) err = start_http();
    if (err == ESP_OK) err = httpd_register_err_handler(s_http, HTTPD_404_NOT_FOUND, on_elsewhere);
    ESP_LOGI(TAG, "setup page: %s; internal memory free %u", esp_err_to_name(err),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    return err;
}

// See web_server.h.
bool web_server_take_setup(web_setup_details_t *details)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    const bool taken = s_details_new;
    if (taken) *details = s_details;
    s_details_new = false;
    xSemaphoreGive(s_lock);
    return taken;
}

// See web_server.h.
void web_server_setup_tried(web_tried_t tried)
{
    if (tried == WEB_TRIED_SAVED) language_store_save(i18n_language());
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_tried = tried;
    s_tried_any = true;
    s_setup = tried == WEB_TRIED_SAVED ? WEB_SETUP_DONE : WEB_SETUP_ASK;
    xSemaphoreGive(s_lock);
    ESP_LOGI(TAG, "setup: result %d; internal memory lowest %u", (int)tried,
             (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
}

// See web_server.h.
void web_server_set_screen(const uint8_t *picture)
{
    if (!ensure_lock()) return;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (s_screen == NULL) s_screen = heap_caps_malloc(GFX_BYTES, MALLOC_CAP_SPIRAM);
    if (s_screen != NULL) memcpy(s_screen, picture, GFX_BYTES);
    xSemaphoreGive(s_lock);
}

// See web_server.h.
void web_server_stop(void)
{
    if (s_http != NULL) httpd_stop(s_http);
    s_http = NULL;
    stop_https();
    memset(s_sessions, 0, sizeof(s_sessions));
    s_retry = 0;
}

// See web_server.h.
unsigned web_server_take_changes(web_wifi_t *wifi)
{
    if (s_lock == NULL) return 0;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    const unsigned changes = s_changes;
    s_changes = 0;
    if (changes & WEB_CHANGED_WIFI) {
        *wifi = s_wifi;
        memset(&s_wifi, 0, sizeof(s_wifi));
    }
    xSemaphoreGive(s_lock);
    return changes;
}

// See web_server.h.
void web_server_set_wifi_failed(const char *ssid)
{
    if (s_lock == NULL) return;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    strlcpy(s_wifi_failed, ssid, sizeof(s_wifi_failed));
    xSemaphoreGive(s_lock);
}
