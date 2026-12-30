# seeed_studio/reterminal/main/CMakeLists.txt
# Purpose:
#   Registers the firmware's main component, which only starts the shared application.
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

idf_component_register(SRCS "main.c" REQUIRES epaper_app)
