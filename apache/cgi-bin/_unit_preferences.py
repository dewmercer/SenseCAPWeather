#!/usr/bin/env python3
# apache/cgi-bin/_unit_preferences.py
#
# Purpose:
#   Reads the visitor's display-unit and wind-arrow choices from browser
#   cookies, with defaults.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
"""Reads the visitor's chosen display units (Temperature/Pressure/Wind
Speed/Rainfall) from browser cookies set by current_weather.py's client-side unit
picker (see its "Unit picker" section) — a per-browser preference, since
this CGI app has no accounts/sessions of its own to store a per-user
setting server-side. Mirrors ios/macos/the watch app's UnitPreferences.swift:
same categories, same option sets, same defaults (Fahrenheit/inHg/
knots/mm), so a fresh visitor sees the same units a fresh app install would.
"""
import os
from http.cookies import SimpleCookie

# Valid cookie values per category, and the fallback used when a cookie is
# absent or names something outside this set (a stale cookie from an older
# version of this app, hand-edited, etc.) — never trust the raw cookie
# value past this validation.
TEMPERATURE_UNITS = ("celsius", "fahrenheit")
# Accepted pressure unit choices.
PRESSURE_UNITS = ("inHg", "mmHg", "hPa")
# Accepted wind speed unit choices.
SPEED_UNITS = ("metersPerSecond", "knots", "mph", "kph", "smootsPerFortnight")
# Rainfall units; a smoot is 1.7018 m.
RAIN_UNITS = ("mm", "in", "smoots")

# Which way the Wind Direction chart's arrows and compass needle point: toward where the wind
# is coming "from" (the meteorological convention, and the default) or "to" where it is going.
WIND_ARROW_CHOICES = ("from", "to")

# Wind-arrow convention when no valid cookie is set; one of WIND_ARROW_CHOICES.
DEFAULT_WIND_ARROWS = "from"

# Cookie holding the visitor's wind-arrow choice (set by current_weather.py's picker).
WIND_ARROWS_COOKIE = "wind_arrows"

# Temperature unit when no valid cookie is set; one of TEMPERATURE_UNITS.
DEFAULT_TEMPERATURE_UNIT = "fahrenheit"
# Pressure unit when no valid cookie is set; one of PRESSURE_UNITS.
DEFAULT_PRESSURE_UNIT = "inHg"
# Wind speed unit when no valid cookie is set; one of SPEED_UNITS.
DEFAULT_SPEED_UNIT = "knots"
# SenseCAP's own rain unit, so the default changes nothing on screen.
DEFAULT_RAIN_UNIT = "mm"

# category -> cookie name, shared with current_weather.py's unit-picker JS
# (which sets these same names) so the two sides never drift apart.
COOKIE_NAMES = {
    "temperature": "unit_temperature",
    "pressure": "unit_pressure",
    "speed": "unit_speed",
    "rain": "unit_rain",
}


def _cookie_value(name):
    """Reads one cookie's raw value from the CGI environment.

    Args:
        name: the cookie's name.

    Returns:
        The cookie's value, or None if it's absent or the whole
        `HTTP_COOKIE` header fails to parse.
    """
    raw = os.environ.get("HTTP_COOKIE", "")
    if not raw:
        return None
    jar = SimpleCookie()
    try:
        jar.load(raw)
    except Exception:
        return None
    morsel = jar.get(name)
    return morsel.value if morsel else None


def current_units():
    """Reads the visitor's currently-selected display units from cookies.

    Returns:
        A dict {"temperature", "pressure", "speed", "rain"} of validated unit
        choice strings (see TEMPERATURE_UNITS/PRESSURE_UNITS/SPEED_UNITS/RAIN_UNITS) —
        a missing or unrecognized cookie for a category falls back to that
        category's default rather than propagating an invalid value.
    """
    temperature = _cookie_value(COOKIE_NAMES["temperature"])
    pressure = _cookie_value(COOKIE_NAMES["pressure"])
    speed = _cookie_value(COOKIE_NAMES["speed"])
    rain = _cookie_value(COOKIE_NAMES["rain"])
    return {
        "temperature": temperature if temperature in TEMPERATURE_UNITS else DEFAULT_TEMPERATURE_UNIT,
        "pressure": pressure if pressure in PRESSURE_UNITS else DEFAULT_PRESSURE_UNIT,
        "speed": speed if speed in SPEED_UNITS else DEFAULT_SPEED_UNIT,
        "rain": rain if rain in RAIN_UNITS else DEFAULT_RAIN_UNIT,
    }


def current_wind_arrows():
    """Reads the visitor's wind-arrow choice from its cookie.

    Returns:
        "from" (arrows point where the wind is coming from) or "to" (where it
        is going); a missing or unrecognized cookie gives `DEFAULT_WIND_ARROWS`.
    """
    value = _cookie_value(WIND_ARROWS_COOKIE)
    return value if value in WIND_ARROW_CHOICES else DEFAULT_WIND_ARROWS
