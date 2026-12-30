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
#include "net/web_server.h"
#include "net/web_setup.h"
#include "net/wifi.h"
#include "storage/settings.h"
#include "storage/web_access.h"
#include "ui/pages.h"
#include "web.h"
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
    web_access_reset_pin(); // the way back in for someone who forgot theirs
    xEventGroupSetBits(s_pairing, PAIRING_DONE);
}

// Notes that the device couldn't join the Wi-Fi network it was given. All
// arguments are unused. Returns: nothing (void).
static void on_wifi_failed(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg, (void)base, (void)id, (void)data;
    xEventGroupSetBits(s_pairing, PAIRING_WIFI_FAILED);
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
    char service[PROVISIONING_NAME_MAX], name[40], network[33];
    web_setup_info_t info;
    provisioning_service_name(service, sizeof(service));
    snprintf(name, sizeof(name), "reTerminal E1002 (%s)", service + strlen(NAME_PREFIX));
    snprintf(network, sizeof(network), "%s%s", board->profile->network_name,
             service + strlen(NAME_PREFIX));
    const esp_err_t err = web_setup_start(network, &info);
    if (err == ESP_OK) {
        pages_draw_setup(&(setup_context_t){.heading = board->profile->set_up, .network = info.network, .password = info.password,
                                            .address = SETUP_NETWORK_ADDRESS, .pin = info.pin, .device = name});
    } else { // the phone app still works
        char text[320];
        ESP_LOGE(TAG, "setup network: %s", esp_err_to_name(err));
        snprintf(text, sizeof(text),
                 tr("In the SenseCAP Weather app on your phone, choose Add SenseCAP Indicator or ePaper Display, then pick %s."),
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
        if (web && web_setup_try(web_save_setup)) {
            vTaskDelay(pdMS_TO_TICKS(WEB_SETUP_DONE_MS));
            break;
        }
        if (bits & PAIRING_WIFI_FAILED) {
            vTaskDelay(pdMS_TO_TICKS(PAIRING_RETRY_MS));
            wifi_prov_mgr_reset_sm_state_on_failure();
            if (web) setup_network_start(info.network, info.password); // the phone's attempt switched it off
        }
        if (buttons_next(0) != BUTTON_NONE) {
            if (can_cancel) break;
            buttons_led(false);
        }
        if (esp_timer_get_time() - start > PAIRING_BATTERY_S * 1000000LL && !power_on_usb()) power_sleep(0);
    }
    esp_restart();
}
