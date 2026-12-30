# seeed_studio/xiao75/CMakeLists.txt
# Purpose:
#   Top-level ESP-IDF project file for the firmware for the black-and-white 7.5-inch kit
#   (XIAO ESP32-S3 Plus on Seeed's XIAO ePaper display board).
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

include(${CMAKE_CURRENT_LIST_DIR}/../shared/esp_idf_version.cmake)

# The library all three displays share, and the application the e-paper displays
# share. This display's own part is in components/epaper_board.
set(EXTRA_COMPONENT_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/../shared/weather_core
    ${CMAKE_CURRENT_LIST_DIR}/../shared/epaper_app)

# Simplified Chinese (weather_core's format/i18n.h), which the Indicator doesn't
# have. For every component, as it changes types in that header.
idf_build_set_property(COMPILE_DEFINITIONS "I18N_CHINESE=1" APPEND)

# Firmware version, logged at boot. Matches the other platforms' app version;
# must be set before project().
set(PROJECT_VER "1.4.3")

project(sensecap_weather_xiao75)
