# seeed_studio/shared/version_check.cmake
# Purpose:
#   Warns when a build's version isn't the one in the project's sdkconfig.defaults.
#   Include it after project().
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

# ESP-IDF reads sdkconfig.defaults only for settings that sdkconfig doesn't have
# yet, so raising the version there doesn't change an sdkconfig made earlier.
# version_built: this build's version. version_default: the one in sdkconfig.defaults.
idf_build_get_property(version_built PROJECT_VER)
file(STRINGS "${CMAKE_SOURCE_DIR}/sdkconfig.defaults" version_default REGEX "^CONFIG_APP_PROJECT_VER=")
string(REGEX REPLACE "^CONFIG_APP_PROJECT_VER=\"(.*)\"$" "\\1" version_default "${version_default}")
if(NOT version_built STREQUAL version_default)
    message(WARNING "This build's version is ${version_built}, but sdkconfig.defaults says ${version_default}. "
        "To use ${version_default}, turn on 'Get the project version from Kconfig' in menuconfig, under "
        "Application manager, and set it there. Or delete sdkconfig and build again, which also resets "
        "any other menuconfig changes.")
endif()
