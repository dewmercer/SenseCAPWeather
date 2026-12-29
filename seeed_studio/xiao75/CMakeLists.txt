# seeed_studio/xiao75/CMakeLists.txt
# Purpose:
#   Top-level ESP-IDF project file for the firmware for the black-and-white 7.5-inch kit
#   (XIAO ESP32-S3 Plus on Seeed's XIAO ePaper display board).
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Stop straight away on an unsupported ESP-IDF. main/idf_component.yml has the same
# range, but 6.x fails on a missing component before that's checked. Set by
# project.cmake: IDF_VERSION_MAJOR and IDF_VERSION_MINOR, the ESP-IDF in use.
set(idf_in_use "${IDF_VERSION_MAJOR}.${IDF_VERSION_MINOR}")
if(idf_in_use VERSION_LESS 5.1 OR idf_in_use VERSION_GREATER_EQUAL 6.0)
    message(FATAL_ERROR "This firmware needs ESP-IDF 5.1 or later, but not 6.x "
        "(tested with 5.3.5). This is ESP-IDF ${idf_in_use}. See seeed_studio/FLASHING.md.")
endif()

# Firmware version, logged at boot. Matches the other platforms' app version;
# must be set before project().
set(PROJECT_VER "1.4.3")

project(sensecap_weather_xiao75)
