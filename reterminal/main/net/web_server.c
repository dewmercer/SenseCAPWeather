// reterminal/main/net/web_server.c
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
#include "net/sensecap_client.h"
#include "net/wifi.h"
#include "storage/credentials_store.h"
#include "storage/settings.h"
#include "ui/gfx.h"
#include "ui/web_page.h"

// Log tag.
static const char *TAG = "web_server";
// Longest form accepted, bytes.
#define BODY_MAX 1024
// Connections each server keeps open. The two servers and the device's own
// requests share CONFIG_LWIP_MAX_SOCKETS.
#define CONNECTIONS 3
// How long a sign-in lasts without use, seconds.
#define SESSION_S (10 * 60)
// Bytes of randomness in a session token, and its length as text with the NUL.
#define TOKEN_BYTES 16
#define TOKEN_TEXT (2 * TOKEN_BYTES + 1)
// Stack of the HTTPS server's task, bytes. Checking a station makes a TLS request from it.
#define HTTPS_STACK 16384
// Wait before trying again after a server couldn't be started, seconds.
#define RETRY_S 60
// Any clock before this, 2025-01-01 UTC, has never been set.
#define EARLIEST_TIME 1735689600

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
    if (ok) session->expires = uptime() + SESSION_S;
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
        session->expires = now + SESSION_S;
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
}

// Checks a station's details with SenseCAP and saves them if it accepts them.
// Takes up to 15 seconds or so. body: the form.
// outcome: receives the translated outcome, not to be freed. Returns: true if they were saved.
static bool change_station(const char *body, const char **outcome)
{
    sensecap_credentials_t before = {0}, after;
    sensecap_reading_t reading; // one is enough to know
    size_t count;
    bool saved = false;
    credentials_store_load(&before);
    after = before;
    if (!web_form_station(body, &after)) {
        *outcome = tr("Enter a device EUI of 16 digits and letters A to F, an Application ID and an API key.");
    } else {
        const esp_err_t err = sensecap_client_fetch_latest_readings(&after, &reading, 1, &count);
        if (err == ESP_ERR_INVALID_RESPONSE) {
            *outcome = tr("SenseCAP did not accept these details, so nothing was changed. Check all three.");
        } else if (err != ESP_OK) {
            *outcome = tr("Could not reach SenseCAP to check these details, so nothing was changed.");
        } else if (credentials_store_save(&after) != ESP_OK) {
            credentials_store_save(&before); // it may have saved some of them
            *outcome = tr("Could not save the settings.");
        } else {
            saved = true;
            *outcome = tr("SenseCAP accepted these details and they are saved. The device is restarting: this page will be "
                          "back in about two minutes.");
        }
    }
    ESP_LOGI(TAG, "station details %s; stack left %u", saved ? "saved" : "not saved", (unsigned)uxTaskGetStackHighWaterMark(NULL));
    memset(&before, 0, sizeof(before));
    memset(&after, 0, sizeof(after));
    return saved;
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
        } else {
            const bool data = strcmp(before.model, after.model) != 0 || memcmp(&before.charts, &after.charts, sizeof(after.charts)) != 0;
            unit_preferences_set(&after.units);
            ok = settings_save_forecast_model(after.model) == ESP_OK && settings_save_charts(&after.charts) == ESP_OK &&
                 settings_save_refresh(&after.refresh) == ESP_OK;
            changed(data ? WEB_CHANGED_DATA : WEB_CHANGED_DISPLAY, NULL);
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
// network and settings are filled in here. Returns: ESP_OK, or an error that
// makes the server close the connection.
static esp_err_t send_page(httpd_req_t *request, web_page_t *page)
{
    char address[16], ssid[WEB_SSID_MAX + 1];
    wifi_address_text(wifi_address(), address);
    wifi_ssid(ssid);
    page->address = address;
    page->ssid = ssid;
    load(&page->settings);
    sensecap_credentials_t station = {0};
    credentials_store_load(&station);
    memset(station.api_key, 0, sizeof(station.api_key)); // never sent
    page->device_eui = station.device_eui;
    page->api_id = station.api_id;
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
    free(html);
    return err;
}

// Answers GET /. request: its user_ctx is non-NULL over HTTPS. Returns: as send_page().
static esp_err_t on_get(httpd_req_t *request)
{
    const bool secure = request->user_ctx != NULL;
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
    web_page_t page = {.secure = secure, .message = message};
    if (web_form_value(body, "action", action, sizeof(action)) && strcmp(action, "login") == 0) {
        web_form_value(body, "pin", pin, sizeof(pin));
        page.signed_in = sign_in(pin, secure, cookie, sizeof(cookie), message, sizeof(message));
        page.error = !page.signed_in;
        if (page.signed_in) httpd_resp_set_hdr(request, "Set-Cookie", cookie);
    } else if (signed_in(request, secure)) {
        page.signed_in = true;
        page.error = !act(body, secure, message, sizeof(message));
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
