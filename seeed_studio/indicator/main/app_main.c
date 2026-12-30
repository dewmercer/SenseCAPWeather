// seeed_studio/indicator/main/app_main.c
// Purpose:
//   Entry point. Boot sequence:
//     1. Saved settings and the history cache.
//     2. display_init(), before Wi-Fi deliberately: if step 3 or 4 fails or
//        hangs, the screen should already be up rather than staying dark with
//        no way to tell why. The theme, brightness and onboard sensors follow.
//     3. wifi_init(), which brings up the TCP/IP stack, the event loop and the
//        Wi-Fi driver, without connecting to anything yet.
//     4. If the Wi-Fi network and SenseCAP credentials are both stored: joins
//        the network, waiting briefly, and starts the dashboard (dashboard.h)
//        either way. Otherwise, starts setup (setup.h), which Settings → Set Up
//        Again also comes back to.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include <stdlib.h>
#include <time.h>

#include "board/backlight.h"
#include "board/display_init.h"
#include "dashboard.h"
#include "esp_log.h"
#include "format/i18n.h"
#include "format/unit_preferences.h"
#include "net/history_cache.h"
#include "net/provisioning.h"
#include "net/time_sync.h"
#include "net/wifi.h"
#include "sensor/onboard_sensor.h"
#include "sensor/onboard_sensor_history.h"
#include "setup.h"
#include "storage/credentials_store.h"
#include "storage/language_store.h"
#include "storage/nvs_util.h"
#include "storage/records_store.h"
#include "storage/theme_store.h"
#include "storage/tile_order_store.h"
#include "ui/night_dim.h"
#include "web.h"

// ESP_LOG tag for this file.
static const char *TAG = "app_main";

// Longest wait for Wi-Fi at boot before showing the dashboard anyway, ms.
// Fixed at 20 seconds.
#define WIFI_TIMEOUT_MS 20000
// Longest wait for a connection to end, when leaving a network, ms.
#define WIFI_LEAVE_MS 1000

// ESP-IDF's application entry point — see this file's top doc comment
// for the full boot sequence this function drives.
// Takes no arguments (ESP-IDF's fixed app_main() signature).
// Returns: nothing (void). Per the standard ESP-IDF contract, returning
// from app_main() is not an error — it just ends the startup task; this
// app keeps running afterward, as noted at the bottom of this function.
void app_main(void)
{
    // Stays UTC: the screens add the station's own offset (format/local_time.h).
    setenv("TZ", "UTC0", 1);
    tzset();

    ESP_ERROR_CHECK(nvs_util_init());
    unit_preferences_init(); // loads saved (or default) display units — see ui/settings_screen.h
    ESP_ERROR_CHECK(tile_order_store_init()); // saved dashboard tile order — see ui/tile_order_screen.h
    // Records card's per-day summaries — non-fatal: on an NVS error the
    // store just starts empty (see storage/records_store.h).
    records_store_init();
    // UI language: the paired phone's, saved at pairing (see
    // storage/language_store.h); English until a phone has sent one. Set
    // before any screen is built, since screens translate their text as
    // they're created.
    i18n_lang_t saved_language;
    language_store_load(&saved_language);
    i18n_set_language(saved_language);

    // Not ESP_ERROR_CHECK'd like the others above — a failure here (PSRAM
    // exhausted) only degrades history charts to permanently empty, it
    // doesn't prevent the rest of the app (Wi-Fi, dashboard tiles,
    // provisioning) from working, so it isn't worth aborting boot over.
    esp_err_t history_cache_err = history_cache_init();
    if (history_cache_err != ESP_OK) {
        ESP_LOGE(TAG, "history_cache_init failed (%s) — history charts will stay empty",
                 esp_err_to_name(history_cache_err));
    }

    ESP_ERROR_CHECK(display_init());

    // Applies the saved (or default, Light) appearance — must come after
    // display_init() (display_set_theme() needs the display driver
    // already registered) and before any screen is created/loaded, so
    // the very first thing the user sees is already in the right theme
    // rather than flashing light-then-dark (or vice versa).
    // display_lvgl_lock()/unlock() wraps this because app_main() runs on
    // its own startup task, not lvgl_task (see display_init.h's doc
    // comment on why every cross-task LVGL touch needs this).
    app_theme_t saved_theme;
    theme_store_load(&saved_theme);
    display_lvgl_lock();
    display_set_theme(saved_theme);
    display_lvgl_unlock();

    // Takes the backlight pin over for PWM (board/backlight.h) and applies
    // the saved brightness right away, so a dimmed setting doesn't flash
    // full brightness through onboarding/boot. Not ESP_ERROR_CHECK'd: on
    // failure the backlight just stays at the BSP's full-on level.
    if (backlight_init() == ESP_OK) {
        display_lvgl_lock();
        night_dim_init();
        display_lvgl_unlock();
    }

    // Starts the RP2040 UART link (see sensor/onboard_sensor.h) as early
    // as possible — deliberately before wifi_init() below, since
    // this link has nothing to do with Wi-Fi/SenseCAP at all, and the
    // sooner it starts, the sooner the onboard CO2/TVOC/temperature/
    // humidity tiles have real data by the time the dashboard first
    // appears (see ui/dashboard_tileview.c's rebuild_tiles(), which
    // seeds those tiles from whatever's already been received). Not
    // ESP_ERROR_CHECK'd, same reasoning as history_cache_init() above —
    // a failure here (e.g. UART driver install failure) only degrades
    // the four onboard-sensor tiles to a permanent "no data yet"
    // placeholder; it doesn't prevent the rest of the app (Wi-Fi,
    // SenseCAP-driven tiles, provisioning) from working.
    esp_err_t onboard_sensor_err = onboard_sensor_init();
    if (onboard_sensor_err != ESP_OK) {
        ESP_LOGE(TAG, "onboard_sensor_init failed (%s) — onboard sensor tiles will stay empty",
                 esp_err_to_name(onboard_sensor_err));
    }

    // Allocates sensor/onboard_sensor_history.h's rolling-24h-history
    // storage — not ESP_ERROR_CHECK'd, same non-fatal reasoning as
    // history_cache_init()/onboard_sensor_init() above: a failure here
    // (PSRAM exhausted) only means the four onboard-sensor tiles' charts
    // stay permanently empty, not that the tiles themselves (or anything
    // else in the app) stop working.
    esp_err_t onboard_sensor_history_err = onboard_sensor_history_init();
    if (onboard_sensor_history_err != ESP_OK) {
        ESP_LOGE(TAG, "onboard_sensor_history_init failed (%s) — onboard sensor history charts will stay empty",
                 esp_err_to_name(onboard_sensor_history_err));
    }

    // Always on, so it can try a lost network less and less often.
    wifi_set_options(&(wifi_options_t){.back_off = true, .leave_ms = WIFI_LEAVE_MS});
    wifi_init();
    web_init(); // the pages for setup and settings; nothing is served yet

    if (provisioning_is_complete()) {
        ESP_LOGI(TAG, "already provisioned — connecting to Wi-Fi");
        sensecap_credentials_t credentials;
        credentials_store_load(&credentials);
        ESP_ERROR_CHECK(wifi_start());
        if (!wifi_wait(WIFI_TIMEOUT_MS)) {
            ESP_LOGE(TAG, "Wi-Fi isn't connected yet — the dashboard fills in once it is");
        }
        time_sync();
        dashboard_start(&credentials);
    } else {
        ESP_LOGI(TAG, "not yet provisioned — showing setup screen (see net/provisioning.h)");
        setup_start();
    }

    // app_main() returning is fine on ESP-IDF (it just ends the startup
    // task) — the dashboard's refresh timer, LVGL's own event dispatch and
    // setup keep the app alive from here.
}
