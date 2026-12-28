// seeed_studio/reterminal/main/app_main.c
// Purpose:
//   Firmware entry point: decides after each wake whether to change page, update,
//   redraw, pair or go back to sleep.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "board/buttons.h"
#include "board/epd.h"
#include "board/power.h"
#include "cJSON.h"
#include "esp_app_desc.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "format/i18n.h"
#include "format/unit_preferences.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "model/device_text.h"
#include "model/page_order.h"
#include "model/prefs.h"
#include "model/schedule.h"
#include "net/provisioning.h"
#include "net/setup_network.h"
#include "net/station_check.h"
#include "net/web_server.h"
#include "net/wifi.h"
#include "nvs_flash.h"
#include "storage/credentials_store.h"
#include "storage/language_store.h"
#include "storage/settings.h"
#include "storage/tile_order_store.h"
#include "storage/wind_arrow_store.h"
#include "ui/gfx.h"
#include "ui/pages.h"
#include "update.h"
#include "wifi_provisioning/manager.h"

// On battery the chip is in deep sleep except while it works: a timer or a
// button restarts it here, with s_state and the snapshot kept in RTC memory. On
// USB the loop in run() keeps going instead.

// Log tag.
static const char *TAG = "app_main";
// Bluetooth name prefix; the phone apps go by it (IndicatorProvisioningClient).
#define NAME_PREFIX "PROV_E1002_"
// How long setup stays on offer on battery, seconds.
#define PAIRING_BATTERY_S (30 * 60)
// Time for the phone to collect a "wrong password" answer before the device
// accepts another attempt, ms.
#define PAIRING_RETRY_MS 10000
// How long the setup page stays up to say that it worked, ms. It reloads every 4 s.
#define SETUP_DONE_MS 10000
// How often USB power and the web page's changes are checked while awake, ms.
#define AWAKE_POLL_MS 1000
// How long the web page stays on after green is pressed on battery, seconds.
#define WEB_BATTERY_S (10 * 60)
// Longest wait to join Wi-Fi, ms.
#define WIFI_TIMEOUT_MS 20000
// Time for the browser to receive its answer before Wi-Fi changes or a restart, ms.
#define WEB_ANSWER_MS 1500

// Pairing events, in s_pairing.
#define PAIRING_DONE BIT0
#define PAIRING_WIFI_FAILED BIT1

// What the device remembers through deep sleep. Zeroed by any other restart.
typedef struct {
    bool paired;          // pairing was complete when last checked
    uint8_t page;         // the page_t on show
    bool notice_drawn;    // the picture has the "no connection" notice
    bool empty_drawn;     // the picture is the "battery empty" notice
    int64_t last_fetch;   // Unix seconds of the last attempt, or 0
    int64_t last_draw;    // Unix seconds of the last redraw, or 0
    uint32_t picture;     // gfx_hash() of what's on the panel
    nws_alerts_t alerts;  // the alerts when it was drawn
} state_t;

// The device's state.
static RTC_DATA_ATTR state_t s_state;
// What the pages show.
static RTC_DATA_ATTR snapshot_t s_snapshot;
// The picture being drawn, GFX_BYTES in PSRAM.
static uint8_t *s_picture;
// Pairing progress; created when pairing starts.
static EventGroupHandle_t s_pairing;
// How often to refresh the screen; read at start-up and after a change.
static refresh_t s_refresh;
// Stack of the task that fetches behind the pages, bytes; update_run() needs 12 KB.
#define FETCH_STACK (16 * 1024)
// How often the buttons are checked during such a fetch, ms.
#define FETCH_POLL_MS 100

// A fetch running in its own task.
typedef struct {
    const sensecap_credentials_t *creds; // the station to fetch
    snapshot_t snapshot;                 // a copy, updated by the task
    SemaphoreHandle_t done;              // given when the task has finished
    bool ok;                             // whether the readings were fetched
} fetch_t;

// The order of the pages; read at the same times.
static page_order_t s_order;
// When the web page goes off on battery, seconds since start-up; 0 when it isn't on.
static int64_t s_web_until;
// The address on the About page as last drawn, and as last put on the panel.
static uint32_t s_drawn_address, s_shown_address;

// Whether the web page was turned on, on battery, and its time isn't up.
// Takes no arguments. Returns: true if so.
static bool web_window(void)
{
    return s_web_until > esp_timer_get_time() / 1000000;
}

// Allocates cJSON's memory in PSRAM: a parsed NWS forecast takes several
// hundred KB. size: bytes. Returns: the memory, or NULL.
static void *json_malloc(size_t size)
{
    return heap_caps_malloc(size, MALLOC_CAP_SPIRAM);
}

// Puts the drawn picture on the panel.
// force: refresh even if it's what the panel already shows.
// Returns: nothing (void); a failure is logged and retried at the next draw.
static void show(bool force)
{
    uint32_t picture = gfx_hash();
    s_shown_address = s_drawn_address;
    if (!force && s_state.last_draw != 0 && picture == s_state.picture) {
        web_server_set_screen(s_picture);
        return;
    }
    esp_err_t err = epd_show(s_picture);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "panel: %s", esp_err_to_name(err));
        return;
    }
    web_server_set_screen(s_picture);
    s_state.picture = picture;
    s_state.alerts = s_snapshot.alerts;
    s_state.last_draw = time(NULL);
}

// Draws the current page, or a notice if there has never been any data.
// usb, battery: the power state. Returns: nothing (void); nothing is shown yet.
static void draw_page(bool usb, int battery)
{
    if (s_snapshot.magic != SNAPSHOT_MAGIC) {
        pages_draw_notice(tr("No Connection"), tr(DEVICE_TEXT_NO_CONNECTION));
        return;
    }
    char address[16], pin[WEB_PIN_DIGITS + 1] = "";
    bool own = false;
    const bool web = usb || web_window();
    s_drawn_address = web ? wifi_address() : 0;
    wifi_address_text(s_drawn_address, address);
    if (s_state.page == PAGE_ABOUT) settings_pin(pin, &own);
    if (own) pin[0] = '\0'; // theirs may be one they use elsewhere
    const time_t now = time(NULL);
    const page_context_t context = {
        .position = page_order_position(&s_order, s_state.page),
        .now = now,
        .battery_percent = battery,
        .usb = usb,
        .always_on = settings_always_on(),
        .wind_arrows = wind_arrow_store_get(),
        .version = esp_app_get_description()->version,
        .address = address,
        .pin = pin,
        .web_until = usb || !web ? 0 : now + s_web_until - esp_timer_get_time() / 1000000,
    };
    pages_draw((page_t)s_state.page, &s_snapshot, &context);
}

// Moves to another page, without drawing it. turn: pages to move, negative for
// back. Returns: nothing (void).
static void turn_page(int turn)
{
    s_state.page = (uint8_t)page_order_turn(&s_order, s_state.page, turn);
}

// Runs a fetch_t. arg: it; must outlive the task. Returns: nothing (void); ends its task.
static void fetch_task(void *arg)
{
    fetch_t *fetch = arg;
    fetch->ok = update_run(fetch->creds, &fetch->snapshot);
    xSemaphoreGive(fetch->done);
    vTaskDelete(NULL);
}

// Fetches in another task, into a copy of the snapshot, so that left and right
// still change the page at once. Only for USB power: on battery the radio and
// the panel mustn't run together. creds: must not be NULL.
// battery: the charge. ok: receives whether the readings were fetched.
// Returns: false if there wasn't the memory, with nothing done.
static bool fetch_behind(const sensecap_credentials_t *creds, int battery, bool *ok)
{
    fetch_t *fetch = heap_caps_malloc(sizeof(*fetch), MALLOC_CAP_SPIRAM);
    if (fetch == NULL) return false;
    fetch->creds = creds;
    fetch->snapshot = s_snapshot;
    fetch->done = xSemaphoreCreateBinary();
    const bool started = fetch->done != NULL &&
                         xTaskCreate(fetch_task, "fetch", FETCH_STACK, fetch, uxTaskPriorityGet(NULL), NULL) == pdPASS;
    if (started) {
        while (xSemaphoreTake(fetch->done, pdMS_TO_TICKS(FETCH_POLL_MS)) != pdTRUE) {
            const int turn = buttons_turns();
            if (turn != 0) {
                turn_page(turn);
                draw_page(true, battery);
                show(false);
            }
            if (!buttons_wait(0)) buttons_led(false);
        }
        s_snapshot = fetch->snapshot;
        *ok = fetch->ok;
    }
    if (fetch->done != NULL) vSemaphoreDelete(fetch->done);
    heap_caps_free(fetch);
    return started;
}

// Updates, then redraws if it's worth it.
// forced: the user pressed green, so always redraw.
// wanted: the user changed something, so redraw if the picture is any different.
// usb, battery: the power state. Returns: nothing (void).
static void update(bool forced, bool wanted, bool usb, int battery)
{
    static sensecap_credentials_t creds;
    credentials_store_load(&creds);
    bool ok;
    // A redraw is coming anyway if the user asked, so then a page change waits for it.
    const bool behind = usb && !forced && !wanted && s_snapshot.magic == SNAPSHOT_MAGIC;
    if (!behind || !fetch_behind(&creds, battery, &ok)) ok = update_run(&creds, &s_snapshot);
    if (!usb && !web_window()) wifi_stop(); // the panel takes half a minute; don't power both
    time_t now = time(NULL);
    s_state.last_fetch = now > 0 ? now : 1;
    // Presses made during the fetch share its redraw.
    const int turn = buttons_turns();
    if (turn != 0) {
        turn_page(turn);
        wanted = true;
    }
    draw_page(usb, battery);
    const bool changed = gfx_hash() != s_state.picture;
    // Only the Dashboard shows alerts.
    bool new_alert = s_state.page == PAGE_DASHBOARD && nws_alerts_has_new(&s_state.alerts, &s_snapshot.alerts);
    bool draw = ok ? schedule_should_draw(&s_refresh, usb, changed, new_alert, now, s_snapshot.utc_offset_s,
                                          s_state.last_draw)
                   : schedule_should_draw_failure(s_snapshot.failures, s_state.notice_drawn, now, s_state.last_draw);
    if (forced || draw || (wanted && changed)) {
        show(true);
        s_state.notice_drawn = s_snapshot.failures >= SCHEDULE_FAILURES_BEFORE_NOTICE;
    }
}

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

// Offers setup until it's complete, then restarts with clean memory: from a
// browser on the device's own network, or by pairing with the phone app.
// On battery it gives up after a while and sleeps until a button is pressed.
// can_cancel: a button press goes back to the pages, because the device is
// already set up. Doesn't return.
static _Noreturn void pair(bool can_cancel)
{
    s_state.paired = false;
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
    snprintf(network, sizeof(network), DEVICE_NETWORK_PREFIX "%s", service + strlen(NAME_PREFIX));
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
        pages_draw_setup(&(setup_context_t){.network = network, .password = password, .address = SETUP_NETWORK_ADDRESS,
                                            .pin = pin, .device = name});
    } else { // the phone app still works
        char text[320];
        ESP_LOGE(TAG, "setup network: %s", esp_err_to_name(err));
        snprintf(text, sizeof(text),
                 tr("In the SenseCAP Weather app on your phone, choose Add SenseCAP Indicator or reTerminal, then pick %s."),
                 name);
        pages_draw_notice(tr(DEVICE_TEXT_SET_UP), text);
    }
    const bool web = err == ESP_OK;
    show(false);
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

// Turns the web page on for a while, on battery, and shows its address.
// battery: the charge. Returns: nothing (void).
static void open_web(int battery)
{
    s_web_until = esp_timer_get_time() / 1000000 + WEB_BATTERY_S;
    if (wifi_connect(WIFI_TIMEOUT_MS)) {
        wifi_sync_time();
        web_server_service(); // before the slow redraw
    }
    draw_page(false, battery);
    show(true);
}

// Does what the web page asked for. usb, battery: the power state. Returns: nothing (void).
static void handle_web(bool usb, int battery)
{
    static web_wifi_t wifi;
    const unsigned changes = web_server_take_changes(&wifi);
    if (changes != 0) {
        settings_refresh(&s_refresh);
        settings_page_order(&s_order);
    }
    // Switching Always on off can put the device to sleep, so let the answer leave first.
    bool sleeping = false;
#if BOARD_XIAO75
    if (changes != 0) {
        const bool was_on = usb;
        power_set_always_on(settings_always_on());
        usb = power_on_usb(); // so what follows is drawn for the new state
        sleeping = was_on && !usb;
    }
#endif
    if ((changes & (WEB_CHANGED_WIFI | WEB_CHANGED_STATION)) || sleeping) vTaskDelay(pdMS_TO_TICKS(WEB_ANSWER_MS));
    if (changes & WEB_CHANGED_WIFI) { // before any restart, which would lose it
        const bool joined = wifi_switch(wifi.ssid, wifi.password, WIFI_TIMEOUT_MS);
        web_server_set_wifi_failed(joined ? "" : wifi.ssid);
        memset(&wifi, 0, sizeof(wifi));
    }
    if (changes & WEB_CHANGED_STATION) {
        // Clears everything known about the old station, as after pairing.
        web_server_stop();
        esp_restart();
    }
    if (changes & WEB_CHANGED_WIFI) web_server_service();
    if (changes & WEB_CHANGED_DATA) {
        update(false, true, usb, battery);
    } else if ((changes & WEB_CHANGED_DISPLAY) ||
               (s_state.page == PAGE_ABOUT && wifi_address() != 0 && wifi_address() != s_shown_address)) {
        draw_page(usb, battery);
        show(false);
    }
}

// The main loop. Returns only never: it sleeps or restarts.
static _Noreturn void run(void)
{
    for (;;) {
        const bool usb = power_on_usb();
        const int battery = power_battery_percent();
#if BOARD_XIAO75
        const bool supplied = power_supplied(); // whatever Always On says
#else
        const bool supplied = usb; // asking the charger again could get another answer
#endif
        if (schedule_battery_empty(supplied, battery)) {
            web_server_stop();
            wifi_stop();
            if (!s_state.empty_drawn) {
                pages_draw_notice(tr("Battery Empty"), tr(DEVICE_TEXT_CHARGE));
                show(false);
                s_state.empty_drawn = true;
            }
            power_sleep(0);
        }

        // Several quick presses make one redraw.
        int turn = buttons_turns();
        bool asked = s_state.empty_drawn; // replace the notice once charged
        s_state.empty_drawn = false;
        for (button_t button; (button = buttons_next(0)) != BUTTON_NONE;) {
            if (button == BUTTON_LEFT) turn--;
            if (button == BUTTON_RIGHT) turn++;
            if (button == BUTTON_GREEN) asked = true;
            if (button == BUTTON_GREEN_HELD) pair(true);
            turn += buttons_turns();
        }
        time_t now = time(NULL);
        if (turn != 0) turn_page(turn);
        const bool due =
            schedule_seconds_to_fetch(&s_refresh, usb, now, s_snapshot.utc_offset_s, s_state.last_fetch) == 0;
        // On USB a due fetch can follow the new page: it seldom needs a redraw of its own.
        const bool page_first = usb && turn != 0 && s_snapshot.magic == SNAPSHOT_MAGIC;
        if (asked && !usb && turn == 0 && s_state.page == PAGE_ABOUT && s_snapshot.magic == SNAPSHOT_MAGIC) {
            open_web(battery);
        } else if (asked || (due && !page_first)) {
            update(asked, turn != 0, usb, battery);
        } else if (turn != 0) {
            draw_page(usb, battery);
            show(false);
        }
        if (usb || web_window()) {
            web_server_service();
            handle_web(usb, battery);
        }
        if (!buttons_wait(0)) buttons_led(false); // else it's for a press still to be handled

        now = time(NULL);
        long left = schedule_seconds_to_fetch(&s_refresh, usb, now, s_snapshot.utc_offset_s, s_state.last_fetch);
        if (usb || web_window()) {
            buttons_wait(left * 1000 < AWAKE_POLL_MS ? (uint32_t)left * 1000 : AWAKE_POLL_MS);
        } else if (!buttons_wait(0)) {
            web_server_stop();
            wifi_stop();
            power_sleep(left > 0 ? left : 1);
        }
    }
}

// Opens NVS and loads the saved settings. Takes no arguments.
// Returns: nothing (void); aborts if NVS can't be used at all.
static void load_settings(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        // Unreadable, so there's nothing to lose; the user has to pair again.
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_ERROR_CHECK(credentials_store_init());
    ESP_ERROR_CHECK(unit_preferences_store_init());
    unit_preferences_init();
    ESP_ERROR_CHECK(tile_order_store_init());
    i18n_lang_t language;
    language_store_load(&language);
    i18n_set_language(language);
    settings_refresh(&s_refresh);
    settings_page_order(&s_order);
    power_set_always_on(settings_always_on());
}

// After a crash on battery, waits out a normal interval, so a fault that keeps
// happening can't drain the battery. Takes no arguments. Returns: nothing (void).
static void sleep_after_crash(void)
{
    esp_reset_reason_t reason = esp_reset_reason();
    bool crashed = reason == ESP_RST_PANIC || reason == ESP_RST_INT_WDT || reason == ESP_RST_TASK_WDT ||
                   reason == ESP_RST_WDT || reason == ESP_RST_BROWNOUT;
    // Always On says to stay awake, but not to keep retrying a supply that failed.
    if (!crashed || (reason == ESP_RST_BROWNOUT ? power_supplied() : power_on_usb())) return;
    ESP_LOGE(TAG, "restarted after a fault (%d)", (int)reason);
    power_sleep(SCHEDULE_FAULT_SLEEP_S);
}

// Entry point, called by ESP-IDF at power-on and after every deep sleep. Takes
// no arguments. Returns: never.
void app_main(void)
{
    // The shared timestamp parsing (http_time.c) assumes UTC.
    setenv("TZ", "UTC0", 1);
    tzset();
    cJSON_InitHooks(&(cJSON_Hooks){.malloc_fn = json_malloc, .free_fn = free});
    power_init();
    buttons_init();
    sleep_after_crash();
    load_settings();

    s_picture = heap_caps_malloc(GFX_BYTES, MALLOC_CAP_SPIRAM);
    if (s_picture == NULL) {
        ESP_LOGE(TAG, "no memory for the picture");
        power_sleep(SCHEDULE_FAULT_SLEEP_S);
    }
    gfx_set_target(s_picture);

    if (!s_state.paired) {
        wifi_init();
        if (!provisioning_is_complete()) pair(false);
        s_state.paired = true;
        s_state.page = s_order.page[0]; // nothing was on show before this start
    }
    run();
}
