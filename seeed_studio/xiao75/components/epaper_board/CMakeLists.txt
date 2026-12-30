# seeed_studio/xiao75/components/epaper_board/CMakeLists.txt
# Purpose:
#   Registers the part of the firmware that only the 7.5-inch black-and-white kit has: its
#   panel driver, pins and settings, as shared/epaper_app needs them.
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

idf_component_register(
    SRCS
        "board/board.c"
        "board/epd_uc8179.c"
    INCLUDE_DIRS
        "."
    EMBED_TXTFILES
        "../../THIRD_PARTY_LICENSES.txt"
    REQUIRES
        driver
        epaper_app # for board/board.h, board/epd.h and the like; it requires this one too
)
