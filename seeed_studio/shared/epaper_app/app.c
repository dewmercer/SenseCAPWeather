// seeed_studio/shared/epaper_app/app.c
// Purpose:
//   The app's main loop: decides after each wake whether to change page, update,
//   redraw, set up or go back to sleep.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "epaper_app.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "board/buttons.h"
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
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "model/page_order.h"
#include "model/schedule.h"
#include "net/provisioning.h"
#include "net/time_sync.h"
#include "net/web_server.h"
#include "net/wifi.h"
#include "setup.h"
#include "storage/credentials_store.h"
#include "storage/language_store.h"
#include "storage/nvs_util.h"
#include "storage/settings.h"
#include "storage/tile_order_store.h"
#include "storage/web_access.h"
#include "storage/wind_arrow_store.h"
#include "ui/gfx.h"
#include "ui/pages.h"
#include "update.h"
#include "web.h"

// On battery the chip is in deep sleep except while it works: a timer or a
// button restarts it here, with s_state and the snapshot kept in RTC memory. On
// USB the loop in run() keeps going instead.

// Log tag.
static const char *TAG = "app";
// How often USB power and the web page's changes are checked while awake, ms.
#define AWAKE_POLL_MS 1000
// How long the web page stays on after green is pressed on battery, seconds.
#define WEB_BATTERY_S (10 * 60)
// Longest wait to join Wi-Fi, ms.
#define WIFI_TIMEOUT_MS 20000
// Time for the browser to receive its answer before Wi-Fi changes or a restart, ms.
#define WEB_ANSWER_MS 1500
// Stack of the task that fetches behind the pages, bytes; update_run() needs 12 KB.
#define FETCH_STACK (16 * 1024)
// How often the buttons are checked during such a fetch, ms.
#define FETCH_POLL_MS 100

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

// A fetch running in its own task.
typedef struct {
    const sensecap_credentials_t *creds; // the station to fetch
    snapshot_t snapshot;                 // a copy, updated by the task
    SemaphoreHandle_t done;              // given when the task has finished
    bool ok;                             // whether the readings were fetched
} fetch_t;

// The device it runs on.
static const board_t *s_board;
// The device's state.
static RTC_DATA_ATTR state_t s_state;
// What the pages show.
static RTC_DATA_ATTR snapshot_t s_snapshot;
// The picture being drawn, gfx_bytes() in PSRAM.
static uint8_t *s_picture;
// How often to refresh the screen; read at start-up and after a change.
static refresh_t s_refresh;
// The order of the pages; read at the same times.
static page_order_t s_order;
// When the web page goes off on battery, seconds since start-up; 0 when it isn't on.
static int64_t s_web_until;
// The address on the About page as last drawn, and as last put on the panel.
static uint32_t s_drawn_address, s_shown_address;

// Loads the order of the pages, which is fixed on a small screen. Takes no
// arguments. Returns: nothing (void).
static void load_page_order(void)
{
    if (board_profile_small(s_board->profile)) s_order = page_order_small();
    else settings_page_order(&s_order);
}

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
        web_set_picture(s_picture);
        return;
    }
    esp_err_t err = s_board->show(s_picture);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "panel: %s", esp_err_to_name(err));
        return;
    }
    web_set_picture(s_picture);
    s_state.picture = picture;
    s_state.alerts = s_snapshot.alerts;
    s_state.last_draw = time(NULL);
}

// Draws the current page, or a notice if there has never been any data.
// usb, battery: the power state. Returns: nothing (void); nothing is shown yet.
static void draw_page(bool usb, int battery)
{
    if (s_snapshot.magic != SNAPSHOT_MAGIC) {
        pages_draw_notice(tr("No Connection"), tr(s_board->profile->no_connection));
        return;
    }
    char address[16], pin[WEB_PIN_DIGITS + 1] = "";
    bool own = false;
    const bool web = usb || web_window();
    s_drawn_address = web ? wifi_address() : 0;
    wifi_address_text(s_drawn_address, address);
    if (s_state.page == PAGE_ABOUT) web_access_pin(pin, &own);
    if (own) pin[0] = '\0'; // theirs may be one they use elsewhere
    const time_t now = time(NULL);
    const page_context_t context = {
        .profile = s_board->profile,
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
    fetch->ok = update_run(s_board, fetch->creds, &fetch->snapshot);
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
    if (!behind || !fetch_behind(&creds, battery, &ok)) ok = update_run(s_board, &creds, &s_snapshot);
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

// setup.h's callback: puts the setup screen on the panel. Takes no arguments. Returns: nothing (void).
static void show_setup(void)
{
    show(false);
}

// Sets the device up. can_cancel: as for setup_run(). Doesn't return.
static _Noreturn void start_setup(bool can_cancel)
{
    s_state.paired = false;
    setup_run(s_board, can_cancel, show_setup);
}

// Turns the web page on for a while, on battery, and shows its address.
// battery: the charge. Returns: nothing (void).
static void open_web(int battery)
{
    s_web_until = esp_timer_get_time() / 1000000 + WEB_BATTERY_S;
    if (wifi_connect(WIFI_TIMEOUT_MS)) {
        time_sync();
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
        load_page_order();
    }
    // Switching Always on off can put the device to sleep, so let the answer leave first.
    bool sleeping = false;
    if (changes != 0 && s_board->profile->always_on_option) {
        const bool was_on = usb;
        power_set_always_on(settings_always_on());
        usb = power_on_usb(); // so what follows is drawn for the new state
        sleeping = was_on && !usb;
    }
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
        const bool supplied = power_supplied(); // asked once, as asking again could get another answer
        const bool usb = supplied || power_always_on();
        const int battery = power_battery_percent();
        if (schedule_battery_empty(supplied, battery)) {
            web_server_stop();
            wifi_stop();
            if (!s_state.empty_drawn) {
                pages_draw_notice(tr("Battery Empty"), tr(s_board->profile->charge));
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
            if (button == BUTTON_GREEN_HELD) start_setup(true);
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
    ESP_ERROR_CHECK(nvs_util_init());
    unit_preferences_init();
    ESP_ERROR_CHECK(tile_order_store_init());
    i18n_lang_t language;
    language_store_load(&language);
    i18n_set_language(language);
    settings_refresh(&s_refresh);
    load_page_order();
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

// See epaper_app.h.
_Noreturn void epaper_app_run(const board_t *board)
{
    s_board = board;
    // Stays UTC: the pages add the station's own offset (format/local_time.h).
    setenv("TZ", "UTC0", 1);
    tzset();
    cJSON_InitHooks(&(cJSON_Hooks){.malloc_fn = json_malloc, .free_fn = free});
    board->init();
    power_init(board);
    buttons_init(board);
    web_init(board);
    sleep_after_crash();
    load_settings();

    const int width = board->profile->width, height = board->profile->height;
    s_picture = heap_caps_malloc((size_t)(width * height / 2), MALLOC_CAP_SPIRAM);
    if (s_picture == NULL) {
        ESP_LOGE(TAG, "no memory for the picture");
        power_sleep(SCHEDULE_FAULT_SLEEP_S);
    }
    gfx_set_target(s_picture, width, height);

    if (!s_state.paired) {
        wifi_init();
        if (!provisioning_is_complete()) start_setup(false);
        s_state.paired = true;
        s_state.page = s_order.page[0]; // nothing was on show before this start
    }
    run();
}
