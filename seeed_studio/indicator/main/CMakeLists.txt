# seeed_studio/indicator/main/CMakeLists.txt
# Purpose:
#   Registers the firmware's main component: what only the Indicator has. The
#   rest is ../../shared/weather_core/.
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

idf_component_register(
    SRCS
        "app_main.c"
        "dashboard.c"
        "setup.c"
        "board/backlight.c"
        "board/display_init.c"
        "fonts/sensecap_latin_14.c"
        "fonts/sensecap_latin_24.c"
        "sensor/cobs.c"
        "sensor/onboard_sensor.c"
        "sensor/onboard_sensor_history.c"
        "storage/brightness_store.c"
        "storage/screen_timeout_store.c"
        "storage/theme_store.c"
        "ui/dashboard_tileview.c"
        "ui/history_chart.c"
        "ui/idle_screen.c"
        "ui/manual_entry_screen.c"
        "ui/measurement_icon.c"
        "ui/night_dim.c"
        "ui/provisioning_choice_screen.c"
        "ui/settings_screen.c"
        "ui/setup_again_screen.c"
        "ui/station_cards.c"
        "ui/tile.c"
        "ui/tile_order_screen.c"
        "ui/wind_direction_view.c"
    INCLUDE_DIRS
        "."
    REQUIRES
        bsp
        driver
        esp_event
        esp_timer
        lvgl
        weather_core
        wifi_provisioning
)
