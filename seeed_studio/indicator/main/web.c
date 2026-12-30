// seeed_studio/indicator/main/web.c
// Purpose:
//   Implementation of web.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "web.h"

#include <string.h>

#include "board/display_init.h"
#include "esp_log.h"
#include "esp_system.h"
#include "format/unit_preferences.h"
#include "format/i18n.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "net/web_server.h"
#include "net/wifi.h"
#include "storage/web_access.h"
#include "storage/wind_arrow_store.h"
#include "ui/dashboard_tileview.h"
#include "ui/idle_screen.h"
#include "ui/night_dim.h"
#include "ui/settings_screen.h"
#include "ui/web_settings.h"

// ESP_LOG tag for this file.
static const char *TAG = "web";
// Stack of web_task(), bytes. Making the HTTPS certificate and redrawing the
// dashboard are what need it.
#define TASK_STACK 12288
// How often web_task() looks for something to do, ms.
#define POLL_MS 500
// Time for the browser to receive its answer before Wi-Fi changes or the device restarts, ms.
#define ANSWER_MS 1500
// Longest wait to join a new Wi-Fi network, ms.
#define WIFI_TIMEOUT_MS 20000

// ../THIRD_PARTY_LICENSES.txt, embedded with a NUL at the end.
extern const char s_licenses[] asm("_binary_THIRD_PARTY_LICENSES_txt_start");

// Reads the saved settings. out: receives them. Returns: nothing (void).
static void load(web_settings_values_t *out)
{
    out->units = unit_preferences_get();
    theme_store_load(&out->theme);
    screen_timeout_store_load(&out->timeout);
    brightness_store_load(&out->brightness, &out->night);
    out->arrows = wind_arrow_store_get();
}

// Writes the settings' fields; see html_part_t. page: the page. context: unused. Returns: nothing (void).
static void write_settings(html_t *page, const void *context)
{
    (void)context;
    web_settings_values_t values;
    load(&values);
    web_settings_write(page, &values);
}

// Saves them; see web_app_t's save_settings. web_task() then applies them, as
// that needs more stack than this has. body, changes, outcome: as there.
// Returns: true if they were saved.
static bool save_settings(const char *body, unsigned *changes, const char **outcome)
{
    web_settings_values_t values;
    load(&values);
    web_settings_read(body, &values);
    *changes = WEB_CHANGED_DISPLAY;
    unit_preferences_set(&values.units);
    const bool saved = theme_store_save(values.theme) == ESP_OK && screen_timeout_store_save(values.timeout) == ESP_OK &&
                       brightness_store_save_level(values.brightness) == ESP_OK &&
                       brightness_store_save_night(values.night) == ESP_OK && wind_arrow_store_set(values.arrows) == ESP_OK;
    if (saved) *outcome = tr("Saved.");
    return saved;
}

// Puts the saved settings into effect, as ui/settings_screen.c does for each
// button. Takes no arguments. Returns: nothing (void).
static void apply_settings(void)
{
    web_settings_values_t values;
    load(&values);
    display_lvgl_lock();
    if (values.theme != display_get_theme()) display_set_theme(values.theme);
    idle_screen_set_timeout(values.timeout);
    night_dim_set_brightness(values.brightness);
    night_dim_set_schedule(values.night);
    dashboard_tileview_refresh_display();
    settings_screen_sync();
    display_lvgl_unlock();
}

// Does what the page asked for. Takes no arguments. Returns: nothing (void).
static void handle_changes(void)
{
    static web_wifi_t wifi;
    const unsigned changes = web_server_take_changes(&wifi);
    if (changes == 0) return;
    if (changes & (WEB_CHANGED_WIFI | WEB_CHANGED_STATION | WEB_CHANGED_LANGUAGE)) vTaskDelay(pdMS_TO_TICKS(ANSWER_MS));
    if (changes & WEB_CHANGED_WIFI) { // before any restart, which would lose it
        const bool joined = wifi_switch(wifi.ssid, wifi.password, WIFI_TIMEOUT_MS);
        web_server_set_wifi_failed(joined ? "" : wifi.ssid);
        memset(&wifi, 0, sizeof(wifi));
    }
    if (changes & (WEB_CHANGED_STATION | WEB_CHANGED_LANGUAGE)) {
        // Every screen's text is set when it's made, and everything known about
        // the old station has to go. A restart does both.
        ESP_LOGI(TAG, "restarting for the new %s", changes & WEB_CHANGED_STATION ? "station" : "language");
        web_server_stop();
        esp_restart();
    }
    if (changes & WEB_CHANGED_DISPLAY) apply_settings();
}

// FreeRTOS task entry point: keeps the page up and carries out its changes.
// arg: unused. Returns: nothing; it never ends.
static void web_task(void *arg)
{
    (void)arg;
    for (;;) {
        web_server_service();
        handle_changes();
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
}

// See web.h.
void web_init(void)
{
    static const web_app_t app = {.licenses = s_licenses, .settings = {.write = write_settings}, .save_settings = save_settings};
    web_server_init(&app);
}

// See web.h.
void web_start(void)
{
    char pin[WEB_PIN_DIGITS + 1];
    bool own;
    web_access_pin(pin, &own); // made up here if there's none, before two tasks can ask at once
    if (xTaskCreate(web_task, "web", TASK_STACK, NULL, tskIDLE_PRIORITY + 3, NULL) != pdPASS) {
        ESP_LOGE(TAG, "not enough memory for the web settings page");
    }
}
