// seeed_studio/shared/epaper_app/setup.c
// Purpose:
//   Implementation of setup.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "setup.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board/buttons.h"
#include "board/power.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "format/i18n.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "model/prefs.h"
#include "net/provisioning.h"
#include "net/setup_network.h"
#include "net/station_check.h"
#include "net/web_server.h"
#include "net/wifi.h"
#include "net/wifi_scan.h"
#include "storage/settings.h"
#include "ui/pages.h"
#include "wifi_provisioning/manager.h"

// Log tag.
static const char *TAG = "setup";
// Bluetooth name prefix; the phone apps go by it (IndicatorProvisioningClient).
#define NAME_PREFIX "PROV_E1002_"
// How long setup stays on offer on battery, seconds.
#define PAIRING_BATTERY_S (30 * 60)
// Time for the phone to collect a "wrong password" answer before the device
// accepts another attempt, ms.
#define PAIRING_RETRY_MS 10000
// How long the setup page stays up to say that it worked, ms. It reloads every 4 s.
#define SETUP_DONE_MS 10000
// Longest wait to join Wi-Fi, ms.
#define WIFI_TIMEOUT_MS 20000
// Time for the browser to receive its answer before Wi-Fi changes, ms.
#define WEB_ANSWER_MS 1500

// Pairing events, in s_pairing.
#define PAIRING_DONE BIT0
#define PAIRING_WIFI_FAILED BIT1

// Pairing progress; created when setup starts.
static EventGroupHandle_t s_pairing;

// provisioning.h's callback for the phone's settings; runs on the Bluetooth task.
// message/length: the JSON. Returns: true if it was understood and saved.
static bool on_prefs(const char *message, size_t length)
{
    prefs_t *prefs = malloc(sizeof(*prefs)); // 1 KB is a lot for that stack
    bool ok = prefs != NULL && prefs_parse(message, length, prefs) && settings_apply(prefs) == ESP_OK;
    free(prefs);
    ESP_LOGI(TAG, "settings from the phone: %s", ok ? "saved" : "refused");
    return ok;
}

// provisioning.h's callback for the end of pairing. Takes no arguments.
// Returns: nothing (void).
static void on_paired(void)
{
    settings_reset_pin(); // the way back in for someone who forgot theirs
    xEventGroupSetBits(s_pairing, PAIRING_DONE);
}

// Notes that the device couldn't join the Wi-Fi network it was given. All
// arguments are unused. Returns: nothing (void).
static void on_wifi_failed(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg, (void)base, (void)id, (void)data;
    xEventGroupSetBits(s_pairing, PAIRING_WIFI_FAILED);
}

// Tries out the details sent with the setup page's form, if there are any, and
// saves them if they work. Takes no arguments. Returns: true once they're saved.
static bool try_setup(void)
{
    static web_setup_details_t details;
    if (!web_server_take_setup(&details)) return false;
    vTaskDelay(pdMS_TO_TICKS(WEB_ANSWER_MS)); // joining may interrupt the device's own network
    web_tried_t tried = WEB_TRIED_NO_WIFI;
    if (wifi_try(details.wifi.ssid, details.wifi.password, WIFI_TIMEOUT_MS)) {
        switch (station_check_and_save(&details.station)) {
        case STATION_SAVED:
            tried = settings_save_page_order(&details.pages) == ESP_OK && wifi_save(details.wifi.ssid, details.wifi.password)
                        ? WEB_TRIED_SAVED : WEB_TRIED_NOT_STORED;
            break;
        case STATION_REFUSED: tried = WEB_TRIED_REFUSED; break;
        case STATION_UNREACHABLE: tried = WEB_TRIED_UNREACHABLE; break;
        case STATION_NOT_STORED: tried = WEB_TRIED_NOT_STORED; break;
        }
        wifi_leave();
    }
    memset(&details, 0, sizeof(details));
    web_server_setup_tried(tried);
    return tried == WEB_TRIED_SAVED;
}

// See setup.h.
_Noreturn void setup_run(const board_t *board, bool can_cancel, void (*show)(void))
{
    web_server_stop();
    s_pairing = xEventGroupCreate();
    configASSERT(s_pairing != NULL);
    wifi_init();
    wifi_stop();
    provisioning_set_options(NAME_PREFIX, on_prefs);
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_PROV_EVENT, WIFI_PROV_CRED_FAIL, on_wifi_failed, NULL));
    ESP_ERROR_CHECK(provisioning_start_ble(on_paired));

    // The app lists the device as "reTerminal E1002 (A1B2C3)".
    char service[PROVISIONING_NAME_MAX], name[40], network[32], password[SETUP_PASSWORD_LENGTH + 1], pin[WEB_PIN_DIGITS + 1];
    bool own;
    provisioning_service_name(service, sizeof(service));
    snprintf(name, sizeof(name), "reTerminal E1002 (%s)", service + strlen(NAME_PREFIX));
    snprintf(network, sizeof(network), "%s%s", board->profile->network_name,
             service + strlen(NAME_PREFIX));
    // Setup is the way back in for someone who forgot the PIN they set.
    if (settings_pin(pin, &own) == ESP_OK && own) {
        settings_reset_pin();
        settings_pin(pin, &own);
    }
    static web_networks_t networks;
    wifi_scan(&networks); // before phones join, as a scan can interrupt them
    esp_err_t err = settings_setup_password(password);
    if (err == ESP_OK) err = setup_network_start(network, password);
    if (err == ESP_OK) err = web_server_start_setup(SETUP_NETWORK_ADDRESS, &networks);
    if (err == ESP_OK) {
        pages_draw_setup(&(setup_context_t){.heading = board->profile->set_up, .network = network, .password = password,
                                            .address = SETUP_NETWORK_ADDRESS, .pin = pin, .device = name});
    } else { // the phone app still works
        char text[320];
        ESP_LOGE(TAG, "setup network: %s", esp_err_to_name(err));
        snprintf(text, sizeof(text),
                 tr("In the SenseCAP Weather app on your phone, choose Add SenseCAP Indicator or reTerminal, then pick %s."),
                 name);
        pages_draw_notice(tr(board->profile->set_up), text);
    }
    const bool web = err == ESP_OK;
    show();
    buttons_led(false);

    const int64_t start = esp_timer_get_time();
    for (;;) {
        EventBits_t bits = xEventGroupWaitBits(s_pairing, PAIRING_DONE | PAIRING_WIFI_FAILED, pdTRUE, pdFALSE,
                                               pdMS_TO_TICKS(500));
        if (bits & PAIRING_DONE) break;
        if (web && try_setup()) {
            vTaskDelay(pdMS_TO_TICKS(SETUP_DONE_MS));
            break;
        }
        if (bits & PAIRING_WIFI_FAILED) {
            vTaskDelay(pdMS_TO_TICKS(PAIRING_RETRY_MS));
            wifi_prov_mgr_reset_sm_state_on_failure();
            if (web) setup_network_start(network, password); // the phone's attempt switched it off
        }
        if (buttons_next(0) != BUTTON_NONE) {
            if (can_cancel) break;
            buttons_led(false);
        }
        if (esp_timer_get_time() - start > PAIRING_BATTERY_S * 1000000LL && !power_on_usb()) power_sleep(0);
    }
    esp_restart();
}
