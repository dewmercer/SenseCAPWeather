# seeed_studio/reterminal/CMakeLists.txt
# Purpose:
#   Top-level ESP-IDF project file for the reTerminal E1002 firmware.
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../shared/epaper_project.cmake)

project(sensecap_weather_reterminal)
include(${CMAKE_CURRENT_LIST_DIR}/../shared/version_check.cmake)
