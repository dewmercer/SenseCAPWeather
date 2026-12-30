# seeed_studio/shared/epaper_app/CMakeLists.txt
# Purpose:
#   Registers epaper_app, everything about the e-paper displays except what
#   each is made of. Needs a project built with I18N_CHINESE
#   (../epaper_project.cmake).
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

idf_component_register(
    SRCS
        "app.c"
        "setup.c"
        "update.c"
        "board/buttons.c"
        "board/power.c"
        "fonts/font_104.c"
        "fonts/font_15.c"
        "fonts/font_18.c"
        "fonts/font_24.c"
        "fonts/font_36.c"
        "fonts/font_zh_15.c"
        "fonts/font_zh_18.c"
        "fonts/font_zh_24.c"
        "fonts/font_zh_36.c"
        "format/forecast.c"
        "format/nws_alerts.c"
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
        "net/nws_alerts_client.c"
        "net/setup_network.c"
        "net/station_check.c"
        "net/web_server.c"
        "net/wifi_scan.c"
        "storage/settings.c"
        "third_party/qrcodegen/qrcodegen.c"
        "ui/gfx.c"
        "ui/page_about.c"
        "ui/page_charts.c"
        "ui/page_dashboard.c"
        "ui/page_forecast.c"
        "ui/page_setup.c"
        "ui/page_station.c"
        "ui/pages.c"
        "ui/qr.c"
        "ui/text_format.c"
        "ui/weather_icon.c"
        "ui/web_page.c"
    INCLUDE_DIRS
        "."
    REQUIRES
        driver
        esp_adc
        esp_app_format
        esp_event
        esp_http_server
        esp_https_server
        esp_netif
        esp_timer
        esp_wifi
        json
        lwip
        mbedtls
        weather_core
        wifi_provisioning
)
