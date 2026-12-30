# seeed_studio/reterminal/main/CMakeLists.txt
# Purpose:
#   Registers the firmware's main component: what only the reTerminal E1002
#   has. The rest is ../../shared/.
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

idf_component_register(
    SRCS
        "main.c"
        "profile.c"
        "board/epd_ed2208.c"
        "board/i2c_device.c"
        "board/sht4x.c"
    INCLUDE_DIRS
        "."
    EMBED_TXTFILES
        "../THIRD_PARTY_LICENSES.txt"
    REQUIRES
        driver
        epaper_app
)
