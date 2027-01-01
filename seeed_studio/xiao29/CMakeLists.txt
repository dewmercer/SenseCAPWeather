# seeed_studio/xiao29/CMakeLists.txt
# Purpose:
#   Top-level ESP-IDF project file for the firmware for the 2.9-inch four-colour display
#   (XIAO ESP32-S3 Plus on Seeed's ePaper Driver Board for XIAO).
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../shared/epaper_project.cmake)

project(sensecap_weather_xiao29)
include(${CMAKE_CURRENT_LIST_DIR}/../shared/version_check.cmake)
