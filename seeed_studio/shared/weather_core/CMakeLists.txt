# seeed_studio/shared/weather_core/CMakeLists.txt
# Purpose:
#   Registers the library that all three displays link: the SenseCAP and Open-Meteo
#   clients, Wi-Fi, Bluetooth pairing, saved settings, unit conversion, weather sums
#   and translations.
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

idf_component_register(
    SRCS
        "format/astronomy.c"
        "format/day_records.c"
        "format/derived.c"
        "format/feels_like.c"
        "format/i18n.c"
        "format/i18n_strings.c"
        "format/i18n_strings_zh.c"
        "format/iso_time.c"
        "format/local_time.c"
        "format/measurement.c"
        "format/rain_accumulation.c"
        "format/station_health.c"
        "format/trend.c"
        "format/unit_conversion.c"
        "format/unit_preferences.c"
        "format/wind_arrows.c"
        "format/wind_rose.c"
        "net/air_quality_client.c"
        "net/history_cache.c"
        "net/http.c"
        "net/provisioning.c"
        "net/retry.c"
        "net/sensecap_client.c"
        "net/station.c"
        "net/time_sync.c"
        "net/wifi.c"
        "storage/credentials_store.c"
        "storage/language_store.c"
        "storage/nvs_util.c"
        "storage/records_store.c"
        "storage/tile_order_store.c"
        "storage/unit_preferences_store.c"
        "storage/wind_arrow_store.c"
    INCLUDE_DIRS
        "."
    REQUIRES
        esp_event
        esp_http_client
        esp_netif
        esp_timer
        esp_wifi
        json
        mbedtls
        nvs_flash
        wifi_provisioning
)
