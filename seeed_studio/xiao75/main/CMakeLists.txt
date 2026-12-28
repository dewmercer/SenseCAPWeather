# seeed_studio/xiao75/main/CMakeLists.txt
# Purpose:
#   Registers the firmware's main component: the panel driver here, plus the
#   sources it compiles in place from the reTerminal firmware
#   (../../reterminal/main) and, through that, the Indicator's.
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

# The Indicator's sources, shared rather than copied. A change to any of these
# files must be built for both devices.
set(shared "${CMAKE_CURRENT_LIST_DIR}/../../indicator/main")
# The reTerminal's sources, likewise.
set(own "${CMAKE_CURRENT_LIST_DIR}/../../reterminal/main")

idf_component_register(
    SRCS
        "board/epd_uc8179.c"
        "${own}/app_main.c"
        "${own}/update.c"
        "${own}/board/buttons.c"
        "${own}/board/power.c"
        "${own}/model/captive_dns.c"
        "${own}/model/charts.c"
        "${own}/model/page_order.c"
        "${own}/model/prefs.c"
        "${own}/model/schedule.c"
        "${own}/model/sensor_math.c"
        "${own}/model/snapshot.c"
        "${own}/model/tiles.c"
        "${own}/model/web_form.c"
        "${own}/net/certificate.c"
        "${own}/net/forecast_client.c"
        "${own}/net/http_get.c"
        "${own}/net/nws_alerts_client.c"
        "${own}/net/setup_network.c"
        "${own}/net/station_check.c"
        "${own}/net/web_server.c"
        "${own}/net/wifi.c"
        "${own}/storage/settings.c"
        "${own}/format/forecast.c"
        "${own}/format/iso_time.c"
        "${own}/format/nws_alerts.c"
        "${own}/fonts/font_15.c"
        "${own}/fonts/font_18.c"
        "${own}/fonts/font_24.c"
        "${own}/fonts/font_36.c"
        "${own}/format/i18n_strings_zh.c"
        "${own}/fonts/font_104.c"
        "${own}/fonts/font_zh_15.c"
        "${own}/fonts/font_zh_18.c"
        "${own}/fonts/font_zh_24.c"
        "${own}/fonts/font_zh_36.c"
        "${own}/ui/gfx.c"
        "${own}/ui/pages.c"
        "${own}/ui/page_dashboard.c"
        "${own}/ui/page_forecast.c"
        "${own}/ui/page_charts.c"
        "${own}/ui/page_station.c"
        "${own}/ui/page_about.c"
        "${own}/ui/page_setup.c"
        "${own}/ui/qr.c"
        "${own}/third_party/qrcodegen/qrcodegen.c"
        "${own}/ui/text_format.c"
        "${own}/ui/weather_icon.c"
        "${own}/ui/web_page.c"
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
        "${own}"
        "${own}/compat"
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

# Simplified Chinese (format/i18n.h), which the Indicator doesn't have, and this
# board's differences from the reTerminal.
target_compile_definitions(${COMPONENT_LIB} PRIVATE I18N_CHINESE=1 BOARD_XIAO75=1)
