# seeed_studio/indicator/CMakeLists.txt
# Purpose:
#   Top-level ESP-IDF project file for the Indicator firmware: locates Seeed's board-support
#   components, silences their warnings, sets the firmware version and declares the project.
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

cmake_minimum_required(VERSION 3.16)

# Standard ESP-IDF top-level project file. Requires ESP-IDF v5.1 or later, but
# not v6.x (built and verified locally against v5.3.5), on $IDF_PATH / a sourced
# export.sh.
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Stop straight away on an unsupported ESP-IDF. main/idf_component.yml has the same
# range, but 6.x fails on a missing component before that's checked. Set by
# project.cmake: IDF_VERSION_MAJOR and IDF_VERSION_MINOR, the ESP-IDF in use.
set(idf_in_use "${IDF_VERSION_MAJOR}.${IDF_VERSION_MINOR}")
if(idf_in_use VERSION_LESS 5.1 OR idf_in_use VERSION_GREATER_EQUAL 6.0)
    message(FATAL_ERROR "This firmware needs ESP-IDF 5.1 or later, but not 6.x "
        "(tested with 5.3.5). This is ESP-IDF ${idf_in_use}. See seeed_studio/FLASHING.md.")
endif()

# The Indicator's screen/touch/RP2040-link bring-up is NOT reimplemented in
# this project (see main/board/display_init.h's doc comment for why) — it
# reuses the "bsp" component from Seeed's own SenseCAP_Indicator_ESP32
# reference firmware instead of vendoring ~2.5MB of board-support C (LCD
# panel driver, touch driver, IO-expander/RP2040 reset sequencing, onboard
# LoRa radio and barometric sensor bring-up) into this git repo. Clone
# that repo as a sibling of this repo so the default path below resolves:
#   cd .. && git clone https://github.com/Seeed-Solution/SenseCAP_Indicator_ESP32.git
# or set SENSECAP_INDICATOR_BSP_DIR to wherever you keep it.
if(DEFINED ENV{SENSECAP_INDICATOR_BSP_DIR})
    set(EXTRA_COMPONENT_DIRS $ENV{SENSECAP_INDICATOR_BSP_DIR})
else()
    set(EXTRA_COMPONENT_DIRS ${CMAKE_CURRENT_LIST_DIR}/../../../SenseCAP_Indicator_ESP32/components)
endif()
# LoRaWAN is a heavyweight, unrelated protocol stack that also lives under
# that components/ dir — this app only needs bsp's board-init/display/
# touch/button pieces, same exclusion Seeed's own indicator_basis example
# applies for the same reason.
set(EXCLUDE_COMPONENTS LoRaWAN)

# The vendored bsp/bus/i2c_devices/lora components carry pre-existing
# warnings (e.g. bus/i2c_bus.c's %d-vs-size_t format specifier) that
# ESP-IDF's default -Werror=all turns fatal — not this project's code to
# fix. Seeed's own indicator_basis example works around the same thing
# the same way (see its top-level CMakeLists.txt); matched here rather
# than patching vendored, not-ours files.
add_compile_options(-w)

# Firmware version, embedded in the app image (esp_app_get_description()'s
# `version`, logged at boot); without it ESP-IDF stamps a `git describe`
# string. Matches the other platforms' app version. Must be set before
# project().
set(PROJECT_VER "1.4.3")

project(sensecap_weather_indicator)
