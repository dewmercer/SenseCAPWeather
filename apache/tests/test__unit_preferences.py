# apache/tests/test__unit_preferences.py
#
# Purpose:
#   Unit tests for _unit_preferences: unit and wind-arrow cookie reading and
#   fallbacks.
#   Test methods take no arguments and return None; each raises AssertionError
#   when an expectation is not met.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
"""Tests for apache/cgi-bin/_unit_preferences.py: current_units()'s cookie
reading/validation/fallback-to-default behavior for each of the three unit
categories.
"""
import os
import unittest
from unittest import mock

import testutil  # noqa: F401

import _unit_preferences as up


class CurrentUnitsTests(unittest.TestCase):
    """Unit tests for _unit_preferences.current_units()."""

    def test_no_cookies_uses_defaults(self):
        """With no HTTP_COOKIE header at all, every category must fall back to its default."""
        with mock.patch.dict(os.environ, {}, clear=True):
            self.assertEqual(
                up.current_units(),
                {"temperature": "fahrenheit", "pressure": "inHg", "speed": "knots", "rain": "mm"},
            )

    def test_valid_cookies_are_respected(self):
        """A valid cookie value for each category must be used as-is."""
        cookie = "unit_temperature=celsius; unit_pressure=hPa; unit_speed=kph"
        with mock.patch.dict(os.environ, {"HTTP_COOKIE": cookie}):
            self.assertEqual(
                up.current_units(),
                {"temperature": "celsius", "pressure": "hPa", "speed": "kph", "rain": "mm"},
            )

    def test_unrecognized_cookie_value_falls_back_to_default(self):
        """A cookie naming a value outside that category's option set must fall back to the default, not propagate the garbage value."""
        with mock.patch.dict(os.environ, {"HTTP_COOKIE": "unit_temperature=kelvin"}):
            self.assertEqual(up.current_units()["temperature"], "fahrenheit")

    def test_missing_single_cookie_falls_back_to_default_for_that_category_only(self):
        """One category's cookie being absent must not affect the others."""
        with mock.patch.dict(os.environ, {"HTTP_COOKIE": "unit_pressure=mmHg"}):
            units = up.current_units()
        self.assertEqual(units, {"temperature": "fahrenheit", "pressure": "mmHg", "speed": "knots", "rain": "mm"})

    def test_smoots_per_fortnight_cookie_is_respected(self):
        """The whimsical "smootsPerFortnight" speed option must be accepted like any other valid choice."""
        with mock.patch.dict(os.environ, {"HTTP_COOKIE": "unit_speed=smootsPerFortnight"}):
            self.assertEqual(up.current_units()["speed"], "smootsPerFortnight")

    def test_malformed_cookie_header_falls_back_to_defaults_rather_than_raising(self):
        """A garbled HTTP_COOKIE value (no `name=value` pairs at all) must not raise — every category still falls back to its default."""
        with mock.patch.dict(os.environ, {"HTTP_COOKIE": "not a cookie;;;==="}):
            self.assertEqual(
                up.current_units(),
                {"temperature": "fahrenheit", "pressure": "inHg", "speed": "knots", "rain": "mm"},
            )

    def test_rain_unit_cookie(self):
        """The rain cookie accepts mm, in and smoots, and defaults to mm."""
        for value, expected in (("in", "in"), ("smoots", "smoots"), ("furlongs", "mm"), ("", "mm")):
            with mock.patch.dict(os.environ, {"HTTP_COOKIE": f"unit_rain={value}"}):
                self.assertEqual(up.current_units()["rain"], expected)


class CurrentWindArrowsTests(unittest.TestCase):
    """Unit tests for _unit_preferences.current_wind_arrows()."""

    def test_no_cookie_defaults_to_from(self):
        """Without the cookie the arrows must point where the wind is coming from."""
        with mock.patch.dict(os.environ, {}, clear=True):
            self.assertEqual(up.current_wind_arrows(), "from")

    def test_valid_cookie_is_respected(self):
        """Both valid values must be returned as-is."""
        with mock.patch.dict(os.environ, {"HTTP_COOKIE": "wind_arrows=to"}):
            self.assertEqual(up.current_wind_arrows(), "to")
        with mock.patch.dict(os.environ, {"HTTP_COOKIE": "wind_arrows=from"}):
            self.assertEqual(up.current_wind_arrows(), "from")

    def test_garbage_cookie_falls_back_to_from(self):
        """An unrecognized value must not propagate."""
        with mock.patch.dict(os.environ, {"HTTP_COOKIE": "wind_arrows=sideways"}):
            self.assertEqual(up.current_wind_arrows(), "from")


if __name__ == "__main__":
    unittest.main()
