// seeed_studio/shared/host_tests/test_storage.c
// Purpose:
//   Host tests for the saved settings, against simulated flash: what comes back
//   after saving, the defaults, the names devices in use already have, and what
//   happens when flash is full or unreadable.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include <stdio.h>
#include <string.h>

#include "check.h"
#include "fake_idf.h"
#include "format/unit_preferences.h"
#include "storage/brightness_store.h"
#include "storage/credentials_store.h"
#include "storage/language_store.h"
#include "storage/nvs_util.h"
#include "storage/screen_timeout_store.h"
#include "storage/settings.h"
#include "storage/web_access.h"
#include "storage/theme_store.h"
#include "storage/tile_order_store.h"
#include "storage/unit_preferences_store.h"
#include "storage/wind_arrow_store.h"
#include "ui/web_settings.h"

// Saves a value the way a device's earlier firmware left it. space, key: where.
// value: the string. Returns: nothing (void).
static void put(const char *space, const char *key, const char *value)
{
    nvs_handle_t handle;
    OK(nvs_open(space, NVS_READWRITE, &handle) == ESP_OK && nvs_set_str(handle, key, value) == ESP_OK);
    OK(nvs_commit(handle) == ESP_OK);
    nvs_close(handle);
}

// Checks that nothing was left open or uncommitted. Takes no arguments. Returns: nothing (void).
static void tidy(void)
{
    OK(fake_nvs_open_handles == 0 && fake_nvs_uncommitted == 0);
}

// Unreadable storage is erased, and other errors aren't hidden.
static void test_init(void)
{
    OK(nvs_util_init() == ESP_OK && fake_nvs_erased == 0);
    fake_nvs_init_error = ESP_ERR_NVS_NO_FREE_PAGES;
    OK(nvs_util_init() == ESP_OK && fake_nvs_erased == 1);
    fake_nvs_init_error = ESP_ERR_NVS_NEW_VERSION_FOUND;
    OK(nvs_util_init() == ESP_OK && fake_nvs_erased == 2);
    fake_nvs_init_error = ESP_ERR_NO_MEM;
    OK(nvs_util_init() == ESP_ERR_NO_MEM && fake_nvs_erased == 2);
}

// Single values: missing, saved, too long, removed and of another type.
static void test_values(void)
{
    char text[6] = "?";
    OK(nvs_util_get_str("a", "s", text, sizeof(text)) == ESP_ERR_NVS_NOT_FOUND && text[0] == '\0');
    OK(nvs_util_get_i32("a", "i", -7) == -7 && nvs_util_get_u8("a", "b", 9) == 9);
    OK(nvs_util_set_str("a", "s", "hello") == ESP_OK && nvs_util_get_str("a", "s", text, sizeof(text)) == ESP_OK);
    OK(strcmp(text, "hello") == 0);
    OK(nvs_util_set_str("a", "s", "longer") == ESP_OK && nvs_util_get_str("a", "s", text, sizeof(text)) != ESP_OK);
    OK(text[0] == '\0');
    OK(nvs_util_set_i32("a", "i", INT32_MIN) == ESP_OK && nvs_util_get_i32("a", "i", 0) == INT32_MIN);
    OK(nvs_util_set_u8("a", "b", 255) == ESP_OK && nvs_util_get_u8("a", "b", 0) == 255);
    OK(nvs_util_get_i32("a", "b", 3) == 3 && nvs_util_get_i32("b", "i", 4) == 4); // another type, another store
    OK(nvs_util_set_str("a", "s", NULL) == ESP_OK && fake_nvs_type("a", "s") == 0);
    OK(nvs_util_set_str("a", "s", NULL) == ESP_OK); // nothing to remove isn't a failure
    fake_nvs_writes_left = 0;
    OK(nvs_util_set_str("a", "s", "x") != ESP_OK && nvs_util_set_i32("a", "i", 1) != ESP_OK);
    OK(nvs_util_set_u8("a", "b", 1) != ESP_OK && nvs_util_get_u8("a", "b", 0) == 255);
    tidy();
}

// The station's details: all three or an error.
static void test_credentials(void)
{
    sensecap_credentials_t in = {"2CF7F1C0AABBCCDD", "ID", "KEY"}, out;
    OK(credentials_store_load(&out) != ESP_OK && out.device_eui[0] == '\0' && out.api_key[0] == '\0');
    OK(credentials_store_save(&in) == ESP_OK && credentials_store_load(&out) == ESP_OK);
    OK(strcmp(out.device_eui, in.device_eui) == 0 && strcmp(out.api_id, "ID") == 0 && strcmp(out.api_key, "KEY") == 0);
    OK(credentials_store_clear() == ESP_OK && credentials_store_load(&out) != ESP_OK);
    fake_nvs_writes_left = 1; // full after the first of them
    OK(credentials_store_save(&in) != ESP_OK && credentials_store_load(&out) != ESP_OK);
    tidy();
}

// Units, language and wind arrows, and their defaults.
static void test_choices(void)
{
    unit_preferences_t units;
    i18n_lang_t language;
    OK(unit_preferences_store_load(&units) == ESP_OK && units.temperature == UNIT_TEMPERATURE_FAHRENHEIT);
    OK(units.pressure == UNIT_PRESSURE_INHG && units.speed == UNIT_SPEED_KNOTS && units.rain == UNIT_RAIN_MM);
    const unit_preferences_t metric = {UNIT_TEMPERATURE_CELSIUS, UNIT_PRESSURE_HPA, UNIT_SPEED_KPH, UNIT_RAIN_INCHES};
    OK(unit_preferences_store_save(&metric) == ESP_OK && unit_preferences_store_load(&units) == ESP_OK);
    OK(units.temperature == metric.temperature && units.pressure == metric.pressure);
    OK(units.speed == metric.speed && units.rain == metric.rain);

    OK(language_store_load(&language) == ESP_OK && language == I18N_EN);
    for (int i = 0; i < I18N_LANG_COUNT; i++) {
        OK(language_store_save((i18n_lang_t)i) == ESP_OK && language_store_load(&language) == ESP_OK && (int)language == i);
    }
    put("sensecap_lang", "language", "tlh");
    OK(language_store_load(&language) == ESP_OK && language == I18N_EN);

    OK(wind_arrow_store_get() == WIND_ARROWS_FROM);
    OK(wind_arrow_store_set(WIND_ARROWS_TO) == ESP_OK && wind_arrow_store_get() == WIND_ARROWS_TO);
    tidy();
}

// The tiles' order and which are hidden, and starting again from flash.
static void test_tiles(void)
{
    static const char *const SHOWN[] = {"4105", "4097", "air_quality"};
    OK(tile_order_store_init() == ESP_OK && !tile_order_is_hidden("4097"));
    OK(tile_order_save_displayed(SHOWN, 3) == ESP_OK && tile_order_set_hidden("4098", true) == ESP_OK);
    OK(tile_order_store_init() == ESP_OK);
    OK(tile_order_saved_index("4105") < tile_order_saved_index("4097"));
    OK(tile_order_saved_index("4097") < tile_order_saved_index("air_quality"));
    OK(tile_order_is_hidden("4098") && !tile_order_is_hidden("4097"));
    OK(tile_order_reset() == ESP_OK && tile_order_store_init() == ESP_OK && !tile_order_is_hidden("4098"));
    tidy();
}

// The Indicator's own settings, and values that a damaged flash might hold.
static void test_indicator(void)
{
    app_theme_t theme;
    screen_timeout_t timeout;
    brightness_level_t level;
    night_dim_t night;
    OK(theme_store_load(&theme) == ESP_OK && theme == APP_THEME_LIGHT);
    OK(screen_timeout_store_load(&timeout) == ESP_OK && timeout == SCREEN_TIMEOUT_10S);
    OK(brightness_store_load(&level, &night) == ESP_OK && level == BRIGHTNESS_100 && night == NIGHT_DIM_OFF);
    OK(theme_store_save(APP_THEME_DARK) == ESP_OK && theme_store_load(&theme) == ESP_OK && theme == APP_THEME_DARK);
    OK(brightness_store_save_level(0) == ESP_OK && brightness_store_save_night(NIGHT_DIM_11PM_7AM) == ESP_OK);
    OK(brightness_store_load(&level, &night) == ESP_OK && level == 0 && night == NIGHT_DIM_11PM_7AM);
    OK(nvs_util_set_u8("sensecap_bright", "level", 200) == ESP_OK && nvs_util_set_u8("sensecap_bright", "night", 200) == ESP_OK);
    OK(brightness_store_load(&level, &night) == ESP_OK && level == BRIGHTNESS_100 && night == NIGHT_DIM_OFF);
    tidy();
}

// The Indicator's part of the web settings page: what it reads from a form, and
// that the page it writes selects the current choices.
static void test_web_settings(void)
{
    static char text[8192];
    web_settings_values_t v = {.units = {UNIT_TEMPERATURE_CELSIUS, UNIT_PRESSURE_HPA, UNIT_SPEED_MPS, UNIT_RAIN_MM}, .theme = APP_THEME_LIGHT,
                               .timeout = SCREEN_TIMEOUT_10S, .brightness = BRIGHTNESS_100, .night = NIGHT_DIM_OFF, .arrows = WIND_ARROWS_FROM};
    const web_settings_values_t before = v;
    web_settings_read("action=settings&theme=blue&timeout=&brightness=99&night=x&arrows=1&temperature=kelvin", &v);
    OK(memcmp(&v, &before, sizeof(v)) == 0); // nothing on offer, so nothing changed
    web_settings_read("temperature=fahrenheit&rain=in&theme=dark&timeout=off&brightness=25&night=11pm&arrows=to", &v);
    OK(v.units.temperature == UNIT_TEMPERATURE_FAHRENHEIT && v.units.rain == UNIT_RAIN_INCHES && v.units.pressure == UNIT_PRESSURE_HPA);
    OK(v.theme == APP_THEME_DARK && v.timeout == SCREEN_TIMEOUT_OFF && v.brightness == BRIGHTNESS_25);
    OK(v.night == NIGHT_DIM_11PM_7AM && v.arrows == WIND_ARROWS_TO);
    html_t page = {.out = text, .size = sizeof(text)};
    web_settings_write(&page, &v);
    OK(page.length < page.size && page.length == strlen(text));
    static const char *const SELECTED[] = {"fahrenheit", "hPa", "metersPerSecond", "in", "dark", "off", "25", "11pm", "to"};
    for (size_t i = 0; i < sizeof(SELECTED) / sizeof(SELECTED[0]); i++) {
        char option[64];
        snprintf(option, sizeof(option), "<option value=\"%s\" selected>", SELECTED[i]);
        OK(strstr(text, option) != NULL);
    }
    tidy();
}

// The e-paper displays' own settings.
static void test_settings(void)
{
    char model[40], pin[WEB_PIN_DIGITS + 1], again[WEB_PIN_DIGITS + 1];
    char password[SETUP_PASSWORD_LENGTH + 1], same[SETUP_PASSWORD_LENGTH + 1];
    bool own = true;
    refresh_t refresh;
    charts_t charts;
    settings_forecast_model(model, sizeof(model));
    settings_refresh(&refresh);
    settings_charts(&charts);
    OK(model[0] == '\0' && !settings_always_on() && charts.count == charts_default().count);
    OK(refresh.battery == SCHEDULE_REFRESH_DEFAULT_MIN && refresh.usb == SCHEDULE_REFRESH_DEFAULT_MIN);

    OK(settings_save_forecast_model("gfs_seamless") == ESP_OK && settings_save_always_on(true) == ESP_OK);
    settings_forecast_model(model, sizeof(model));
    OK(strcmp(model, "gfs_seamless") == 0 && settings_always_on());
    OK(settings_save_refresh(&(refresh_t){.battery = 60, .usb = 15}) == ESP_OK);
    settings_refresh(&refresh);
    OK(refresh.battery == 60 && refresh.usb == 15);

    OK(web_access_pin(pin, &own) == ESP_OK && !own && strlen(pin) == WEB_PIN_DIGITS);
    OK(web_access_pin(again, &own) == ESP_OK && strcmp(pin, again) == 0); // made up once
    OK(web_access_save_pin("1234") == ESP_OK && web_access_pin(again, &own) == ESP_OK && own && strcmp(again, "1234") == 0);
    OK(web_access_reset_pin() == ESP_OK && web_access_pin(again, &own) == ESP_OK && !own);
    OK(web_access_setup_password(password) == ESP_OK && web_access_setup_password(same) == ESP_OK);
    OK(strlen(password) == SETUP_PASSWORD_LENGTH && strcmp(password, same) == 0);
    tidy();
}

// Where everything is, and as what: a device keeps its settings through an
// update only while none of this changes.
static void test_names(void)
{
    static const struct { const char *space, *key; char type; } NAMES[] = {
        {"sensecap_creds", "device_eui", 's'}, {"sensecap_creds", "api_id", 's'}, {"sensecap_creds", "api_key", 's'},
        {"sensecap_units", "temperature", 'i'}, {"sensecap_units", "pressure", 'i'}, {"sensecap_units", "speed", 'i'},
        {"sensecap_units", "rain", 'i'}, {"sensecap_order", "order", 's'}, {"sensecap_order", "hidden", 's'},
        {"sensecap_lang", "language", 's'}, {"sensecap_wind", "convention", 'i'}, {"reterminal", "model", 's'},
        {"reterminal", "charts", 's'}, {"reterminal", "refresh", 's'}, {"reterminal", "pages", 's'},
        {"reterminal", "always_on", 's'}, {"reterminal", "pin", 's'}, {"reterminal", "own_pin", 's'},
        {"reterminal", "setup_password", 's'}, {"sensecap_theme", "theme", 'i'}, {"sensecap_idle", "timeout", 'i'},
        {"sensecap_bright", "level", 'b'}, {"sensecap_bright", "night", 'b'},
    };
    static const char *const SHOWN[] = {"4097"};
    const sensecap_credentials_t creds = {"EUI", "ID", "KEY"};
    const charts_t charts = charts_default();
    const page_order_t pages = page_order_default();
    char pin[WEB_PIN_DIGITS + 1], password[SETUP_PASSWORD_LENGTH + 1];
    bool own;
    unit_preferences_t units;
    unit_preferences_store_load(&units);
    credentials_store_save(&creds);
    unit_preferences_store_save(&units);
    tile_order_save_displayed(SHOWN, 1);
    tile_order_set_hidden("4098", true);
    language_store_save(I18N_DE);
    wind_arrow_store_set(WIND_ARROWS_TO);
    settings_save_forecast_model("x");
    settings_save_charts(&charts);
    settings_save_refresh(&(refresh_t){.battery = 30, .usb = 30});
    settings_save_page_order(&pages);
    settings_save_always_on(false);
    web_access_pin(pin, &own);
    web_access_save_pin("1234");
    web_access_setup_password(password);
    theme_store_save(APP_THEME_DARK);
    screen_timeout_store_save(SCREEN_TIMEOUT_10S);
    brightness_store_save_level(BRIGHTNESS_100);
    brightness_store_save_night(NIGHT_DIM_OFF);
    for (size_t i = 0; i < sizeof(NAMES) / sizeof(NAMES[0]); i++) {
        if (fake_nvs_type(NAMES[i].space, NAMES[i].key) == NAMES[i].type) continue;
        printf("%s/%s: ", NAMES[i].space, NAMES[i].key);
        OK(!"saved under this name and type");
    }
    tidy();
}

// Runs every test. Takes no arguments. Returns: 0 if all passed, else 1.
int main(void)
{
    FRESH(test_init);
    FRESH(test_values);
    FRESH(test_credentials);
    FRESH(test_choices);
    FRESH(test_tiles);
    FRESH(test_indicator);
    FRESH(test_web_settings);
    FRESH(test_settings);
    FRESH(test_names);
    return finish("storage");
}
