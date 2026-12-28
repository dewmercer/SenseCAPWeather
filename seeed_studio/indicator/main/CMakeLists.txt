# seeed_studio/indicator/main/CMakeLists.txt
# Purpose:
#   Registers the firmware's main component: its source files, include directory and the ESP-
#   IDF components it requires.
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

idf_component_register(
    SRCS
        "app_main.c"
        "storage/credentials_store.c"
        "storage/unit_preferences_store.c"
        "storage/theme_store.c"
        "storage/screen_timeout_store.c"
        "storage/tile_order_store.c"
        "storage/brightness_store.c"
        "storage/records_store.c"
        "storage/language_store.c"
        "storage/wind_arrow_store.c"
        "net/http_time.c"
        "net/sensecap_client.c"
        "net/air_quality_client.c"
        "net/history_cache.c"
        "net/provisioning.c"
        "net/retry.c"
        "net/wifi_link.c"
        "sensor/cobs.c"
        "sensor/onboard_sensor.c"
        "sensor/onboard_sensor_history.c"
        "format/measurement.c"
        "format/rain_accumulation.c"
        "format/unit_conversion.c"
        "format/unit_preferences.c"
        "format/local_time.c"
        "format/trend.c"
        "format/feels_like.c"
        "format/station_health.c"
        "format/astronomy.c"
        "format/derived.c"
        "format/wind_rose.c"
        "format/wind_arrows.c"
        "format/day_records.c"
        "format/i18n.c"
        "format/i18n_strings.c"
        "fonts/sensecap_latin_14.c"
        "fonts/sensecap_latin_24.c"
        "ui/dashboard_tileview.c"
        "ui/tile.c"
        "ui/history_chart.c"
        "ui/wind_direction_view.c"
        "ui/settings_screen.c"
        "ui/tile_order_screen.c"
        "ui/idle_screen.c"
        "ui/night_dim.c"
        "ui/provisioning_choice_screen.c"
        "ui/manual_entry_screen.c"
        "ui/setup_again_screen.c"
        "ui/station_cards.c"
        "board/display_init.c"
        "board/backlight.c"
    INCLUDE_DIRS
        "."
    REQUIRES
        nvs_flash
        esp_wifi
        esp_netif
        esp_event
        esp_timer
        esp_http_client
        wifi_provisioning
        json
        lvgl
        mbedtls
        bsp
        driver
)
