# seeed_studio/reterminal/main/CMakeLists.txt
# Purpose:
#   Registers the firmware's main component: its own sources plus the ones it
#   compiles in place from the Indicator firmware (../../indicator/main).
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

# The Indicator's sources, shared rather than copied. A change to any of these
# files must be built for both devices.
set(shared "${CMAKE_CURRENT_LIST_DIR}/../../indicator/main")

idf_component_register(
    SRCS
        "app_main.c"
        "update.c"
        "board/buttons.c"
        "board/epd_ed2208.c"
        "board/i2c_device.c"
        "board/power.c"
        "board/sht4x.c"
        "model/captive_dns.c"
        "model/charts.c"
        "model/page_order.c"
        "model/prefs.c"
        "model/schedule.c"
        "model/sensor_math.c"
        "model/snapshot.c"
        "model/tiles.c"
        "model/web_form.c"
        "net/certificate.c"
        "net/forecast_client.c"
        "net/http_get.c"
        "net/nws_alerts_client.c"
        "net/setup_network.c"
        "net/station_check.c"
        "net/web_server.c"
        "net/wifi.c"
        "storage/settings.c"
        "format/forecast.c"
        "format/iso_time.c"
        "format/nws_alerts.c"
        "fonts/font_15.c"
        "fonts/font_18.c"
        "fonts/font_24.c"
        "fonts/font_36.c"
        "format/i18n_strings_zh.c"
        "fonts/font_104.c"
        "fonts/font_zh_15.c"
        "fonts/font_zh_18.c"
        "fonts/font_zh_24.c"
        "fonts/font_zh_36.c"
        "ui/gfx.c"
        "ui/pages.c"
        "ui/page_dashboard.c"
        "ui/page_forecast.c"
        "ui/page_charts.c"
        "ui/page_station.c"
        "ui/page_about.c"
        "ui/page_setup.c"
        "ui/qr.c"
        "third_party/qrcodegen/qrcodegen.c"
        "ui/text_format.c"
        "ui/weather_icon.c"
        "ui/web_page.c"
        "${shared}/net/http_time.c"
        "${shared}/net/sensecap_client.c"
        "${shared}/net/air_quality_client.c"
        "${shared}/net/history_cache.c"
        "${shared}/net/provisioning.c"
        "${shared}/storage/credentials_store.c"
        "${shared}/storage/language_store.c"
        "${shared}/storage/records_store.c"
        "${shared}/storage/tile_order_store.c"
        "${shared}/storage/unit_preferences_store.c"
        "${shared}/storage/wind_arrow_store.c"
        "${shared}/format/astronomy.c"
        "${shared}/format/day_records.c"
        "${shared}/format/derived.c"
        "${shared}/format/feels_like.c"
        "${shared}/format/i18n.c"
        "${shared}/format/i18n_strings.c"
        "${shared}/format/local_time.c"
        "${shared}/format/measurement.c"
        "${shared}/format/rain_accumulation.c"
        "${shared}/format/station_health.c"
        "${shared}/format/trend.c"
        "${shared}/format/unit_conversion.c"
        "${shared}/format/unit_preferences.c"
        "${shared}/format/wind_arrows.c"
        "${shared}/format/wind_rose.c"
    INCLUDE_DIRS
        "."
        "compat"
        "${shared}"
    EMBED_TXTFILES
        "../THIRD_PARTY_LICENSES.txt"
    REQUIRES
        driver
        esp_adc
        esp_app_format
        esp_event
        esp_http_client
        esp_http_server
        esp_https_server
        esp_netif
        esp_timer
        esp_wifi
        json
        lwip
        mbedtls
        nvs_flash
        wifi_provisioning
)

# Simplified Chinese (format/i18n.h), which the Indicator doesn't have.
target_compile_definitions(${COMPONENT_LIB} PRIVATE I18N_CHINESE=1)
