// seeed_studio/indicator/main/setup.c
// Purpose:
//   Implementation of setup.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "setup.h"

#include "board/display_init.h"
#include "dashboard.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "net/provisioning.h"
#include "net/time_sync.h"
#include "net/wifi.h"
#include "storage/credentials_store.h"
#include "ui/manual_entry_screen.h"
#include "ui/provisioning_choice_screen.h"
#include "wifi_provisioning/manager.h"

// ESP_LOG tag for this file.
static const char *TAG = "setup";

// Longest wait for a network entered by hand to be joined, ms. Fixed at 20 seconds.
#define WIFI_TIMEOUT_MS 20000

// Something for setup_task() to do.
typedef enum {
    SETUP_PAIR = 0,      // the user chose "Pair with Phone"
    SETUP_PAIRING_FAILED, // the phone sent a Wi-Fi network that can't be joined
    SETUP_PAIRED,        // pairing finished, and Wi-Fi is connected
    SETUP_MANUAL,        // the user chose "Enter Manually"
    SETUP_SUBMIT,        // the user filled in the form; see s_entry
} setup_step_t;

// Most steps waiting at once; more than one of each can't pile up. Fixed.
#define SETUP_QUEUE_LENGTH 8

// Time for the phone to collect a "wrong password" answer before the device
// accepts another attempt, ms. Same as the reTerminal's.
#define PAIRING_RETRY_MS 10000

// The steps waiting for setup_task(). NULL unless this boot shows setup.
static QueueHandle_t s_setup_steps = NULL;
// What the user entered by hand: ui/manual_entry_screen.c's own copy. Set
// before SETUP_SUBMIT is sent.
static const manual_entry_t *s_entry = NULL;

// Passes a step to setup_task(). Everything below up to setup_task() runs on
// the LVGL or event task, neither of which may wait for Wi-Fi or Bluetooth.
// step: what to do. Returns: nothing (void).
static void send_setup_step(setup_step_t step)
{
    if (xQueueSend(s_setup_steps, &step, 0) != pdTRUE) ESP_LOGE(TAG, "setup: step %d lost", (int)step);
}

// net/provisioning.h's completion callback. Takes no arguments. Returns: nothing (void).
static void on_ble_provisioning_complete(void)
{
    send_setup_step(SETUP_PAIRED);
}

// Event handler for WIFI_PROV_CRED_FAIL. All arguments are unused. Returns: nothing (void).
static void on_ble_wifi_failed(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg, (void)base, (void)id, (void)data;
    send_setup_step(SETUP_PAIRING_FAILED);
}

// ui/provisioning_choice_screen.h's "Pair with Phone" callback. Takes no
// arguments. Returns: nothing (void).
static void on_pair_chosen(void)
{
    send_setup_step(SETUP_PAIR);
}

// ui/provisioning_choice_screen.h's "Enter Manually" callback. Takes no
// arguments. Returns: nothing (void).
static void on_manual_entry_chosen(void)
{
    send_setup_step(SETUP_MANUAL);
}

// ui/manual_entry_screen.h's completion callback. entry: what the user
// entered. Returns: nothing (void).
static void on_manual_entry_submitted(const manual_entry_t *entry)
{
    s_entry = entry;
    send_setup_step(SETUP_SUBMIT);
}

// Shows ui/provisioning_choice_screen.h. Must be called from the LVGL task,
// or with display_lvgl_lock() held. Takes no arguments. Returns: nothing (void).
static void show_provisioning_choice(void)
{
    provisioning_choice_screen_show(on_pair_chosen, on_manual_entry_chosen);
}

// FreeRTOS task entry point: does the slow parts of setup, one at a time,
// until the device is set up.
// arg: unused. Returns: nothing — it restarts the device or deletes its task.
static void setup_task(void *arg)
{
    (void)arg;
    for (;;) {
        setup_step_t step;
        xQueueReceive(s_setup_steps, &step, portMAX_DELAY);
        switch (step) {
        case SETUP_PAIR:
            wifi_leave(); // the pairing service drives the Wi-Fi itself
            if (provisioning_start_ble(on_ble_provisioning_complete) != ESP_OK) {
                ESP_LOGE(TAG, "failed to start BLE provisioning — showing setup screen again");
                display_lvgl_lock();
                show_provisioning_choice();
                display_lvgl_unlock();
            }
            break;
        case SETUP_PAIRING_FAILED:
            // Also erases that network, which the pairing service saved before
            // trying it, and accepts another from the phone.
            vTaskDelay(pdMS_TO_TICKS(PAIRING_RETRY_MS));
            wifi_prov_mgr_reset_sm_state_on_failure();
            break;
        case SETUP_PAIRED: {
            sensecap_credentials_t credentials;
            if (credentials_store_load(&credentials) != ESP_OK) {
                // The phone must send them before the Wi-Fi network, as that
                // ends pairing. Start again: the Bluetooth memory is gone.
                ESP_LOGE(TAG, "paired, but without SenseCAP credentials — restarting into setup");
                esp_restart();
            }
            wifi_keep();
            time_sync();
            dashboard_start(&credentials);
            vTaskDelete(NULL);
            break;
        }
        case SETUP_MANUAL:
            // Otherwise anyone nearby could go on sending settings. Whatever
            // they sent is dropped too: without credentials, the device can't
            // start as if a network saved by unfinished pairing were set up.
            provisioning_stop_ble();
            credentials_store_clear();
            display_lvgl_lock();
            manual_entry_screen_show(on_manual_entry_submitted, show_provisioning_choice);
            display_lvgl_unlock();
            break;
        case SETUP_SUBMIT:
            if (wifi_try_and_save(s_entry->ssid, s_entry->password, WIFI_TIMEOUT_MS)) {
                credentials_store_save(&s_entry->credentials);
                esp_restart(); // into the dashboard, with all of the memory pairing used
            }
            display_lvgl_lock();
            manual_entry_screen_show_failed();
            display_lvgl_unlock();
            break;
        }
    }
}

// See setup.h.
void setup_start(void)
{
    s_setup_steps = xQueueCreate(SETUP_QUEUE_LENGTH, sizeof(setup_step_t));
    configASSERT(s_setup_steps != NULL);
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_PROV_EVENT, WIFI_PROV_CRED_FAIL, on_ble_wifi_failed, NULL));
    BaseType_t started = xTaskCreate(setup_task, "setup", 8192, NULL, tskIDLE_PRIORITY + 5, NULL);
    configASSERT(started == pdPASS);
    display_lvgl_lock();
    show_provisioning_choice();
    display_lvgl_unlock();
}
