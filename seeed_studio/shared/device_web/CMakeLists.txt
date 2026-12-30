# seeed_studio/shared/device_web/CMakeLists.txt
# Purpose:
#   Registers device_web, which every display uses: the web pages for setup and
#   settings, and the display's own Wi-Fi network for setup.
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

idf_component_register(
    SRCS
        "model/captive_dns.c"
        "model/unit_form.c"
        "model/web_form.c"
        "net/certificate.c"
        "net/setup_network.c"
        "net/station_check.c"
        "net/web_server.c"
        "net/web_setup.c"
        "net/wifi_scan.c"
        "storage/web_access.c"
        "ui/html.c"
        "ui/web_page.c"
    INCLUDE_DIRS
        "."
    REQUIRES
        esp_event
        esp_http_server
        esp_https_server
        esp_netif
        esp_timer
        esp_wifi
        lwip
        mbedtls
        nvs_flash
        weather_core
)
