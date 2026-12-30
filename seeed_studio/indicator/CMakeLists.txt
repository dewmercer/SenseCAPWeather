# seeed_studio/indicator/CMakeLists.txt
# Purpose:
#   Top-level ESP-IDF project file for the Indicator firmware: locates Seeed's board-support
#   components, silences their warnings and declares the project.
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

cmake_minimum_required(VERSION 3.16)

# Standard ESP-IDF top-level project file. Requires ESP-IDF v5.1 or later, but
# not v6.x (the devices run v5.3.5 builds; v5.5.4 also builds), on $IDF_PATH / a sourced
# export.sh.
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../shared/esp_idf_version.cmake)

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
if(NOT EXISTS "${EXTRA_COMPONENT_DIRS}/bsp")
    message(FATAL_ERROR "Seeed's board-support code isn't at ${EXTRA_COMPONENT_DIRS}. Clone "
        "https://github.com/Seeed-Solution/SenseCAP_Indicator_ESP32 beside this repository, or set "
        "SENSECAP_INDICATOR_BSP_DIR to its components directory. See seeed_studio/FLASHING.md.")
endif()
# The code shared with the other displays. Not epaper_app, which is beside it.
list(APPEND EXTRA_COMPONENT_DIRS ${CMAKE_CURRENT_LIST_DIR}/../shared/weather_core
                                 ${CMAKE_CURRENT_LIST_DIR}/../shared/device_web)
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

project(sensecap_weather_indicator)
include(${CMAKE_CURRENT_LIST_DIR}/../shared/version_check.cmake)

# Four of Seeed's components pass a few pointers of slightly the wrong type. ESP-IDF
# 5.5's compiler makes that an error even with -w, where 5.3's only warned.
foreach(component bsp i2c_devices lora radio_drivers)
    idf_component_get_property(library ${component} COMPONENT_LIB)
    target_compile_options(${library} PRIVATE $<$<COMPILE_LANGUAGE:C>:-Wno-error=incompatible-pointer-types>)
endforeach()
