# seeed_studio/shared/epaper_project.cmake
# Purpose:
#   What every e-paper display's project needs before project(): the shared
#   components and Simplified Chinese.
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

include(${CMAKE_CURRENT_LIST_DIR}/esp_idf_version.cmake)

list(APPEND EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/weather_core"
    "${CMAKE_CURRENT_LIST_DIR}/device_web"
    "${CMAKE_CURRENT_LIST_DIR}/epaper_app")

# Simplified Chinese (weather_core's format/i18n.h), for which epaper_app has the
# fonts. Every component must agree on it, so it's set for the whole build.
idf_build_set_property(COMPILE_DEFINITIONS "I18N_CHINESE=1" APPEND)
