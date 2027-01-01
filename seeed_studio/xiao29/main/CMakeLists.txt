# seeed_studio/xiao29/main/CMakeLists.txt
# Purpose:
#   Registers the firmware's main component: what only the 2.9-inch display has.
#   The rest is ../../shared/.
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

idf_component_register(
    SRCS
        "main.c"
        "profile.c"
        "board/epd_jd79661.c"
    INCLUDE_DIRS
        "."
    EMBED_TXTFILES
        "../THIRD_PARTY_LICENSES.txt"
    REQUIRES
        driver
        epaper_app
)
