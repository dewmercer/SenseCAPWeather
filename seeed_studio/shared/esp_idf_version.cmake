# seeed_studio/shared/esp_idf_version.cmake
# Purpose:
#   Stops a firmware's build straight away on an unsupported ESP-IDF. Each firmware's
#   top-level CMakeLists.txt includes it after ESP-IDF's project.cmake.
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

# Each main/idf_component.yml has the same range, but 6.x fails on a missing
# component before that's checked. Set by project.cmake: IDF_VERSION_MAJOR and
# IDF_VERSION_MINOR, the ESP-IDF in use.
set(idf_in_use "${IDF_VERSION_MAJOR}.${IDF_VERSION_MINOR}")
if(idf_in_use VERSION_LESS 5.1 OR idf_in_use VERSION_GREATER_EQUAL 6.0)
    message(FATAL_ERROR "This firmware needs ESP-IDF 5.1 or later, but not 6.x "
        "(tested with 5.3.5). This is ESP-IDF ${idf_in_use}. See seeed_studio/FLASHING.md.")
endif()
