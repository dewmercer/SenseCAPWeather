# daemons/publishers/cwop/tests/test_config.py
#
# Purpose:
#   Unit tests for the CWOP publisher's configuration loading
#   (src/config.py).
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
"""Tests for daemons/publishers/cwop/src/config.py.

Covers load_config()'s missing-file/missing-section/missing-key
validation, latitude/longitude parsing and range checks, port/interval
validation, the happy path's defaults (host, port, passcode, check
interval), explicit overrides being honored, calc_passcode()'s
callsign-to-passcode algorithm (SSID-stripping, case-insensitivity,
15-bit range), and config_path()'s environment-variable override.
"""
import os
import tempfile
import unittest
from unittest import mock

import testutil  # noqa: F401

import config
import config_cases
import publisher


class LoadConfigTests(unittest.TestCase):
    """Unit tests for config.load_config()."""

    def _write_ini(self, contents):
        """Write `contents` to a fresh temporary cwop_publisher.ini file and return its path.

        Args:
            contents (str): Text of the INI file.

        Returns:
            str: Path of the file, removed at test cleanup.
        """
        tmpdir = tempfile.TemporaryDirectory()
        self.addCleanup(tmpdir.cleanup)
        path = os.path.join(tmpdir.name, "cwop_publisher.ini")
        with open(path, "w", encoding="utf-8") as f:
            f.write(contents)
        return path

    def test_missing_file_raises(self):
        """A path with no file at all must raise ConfigError."""
        with self.assertRaises(config.ConfigError):
            config.load_config("/nonexistent/cwop_publisher.ini")

    def test_missing_cwop_section_raises(self):
        """A config file with no [cwop] section must raise ConfigError naming the missing section."""
        path = self._write_ini("[publisher]\n")
        with self.assertRaises(config.ConfigError) as ctx:
            config.load_config(path)
        self.assertIn("[cwop]", str(ctx.exception))

    def test_missing_publisher_section_raises(self):
        """A config file with no [publisher] section must raise ConfigError naming the missing section."""
        path = self._write_ini(
            "[cwop]\nstation_id = CW1\nlatitude = 1.0\nlongitude = 2.0\n"
        )
        with self.assertRaises(config.ConfigError) as ctx:
            config.load_config(path)
        self.assertIn("[publisher]", str(ctx.exception))

    def test_missing_station_id_raises(self):
        """A [cwop] section missing station_id must raise ConfigError."""
        path = self._write_ini("[cwop]\nlatitude = 1.0\nlongitude = 2.0\n[publisher]\n")
        with self.assertRaises(config.ConfigError):
            config.load_config(path)

    def test_missing_latitude_raises(self):
        """A [cwop] section missing latitude must raise ConfigError."""
        path = self._write_ini("[cwop]\nstation_id = CW1\nlongitude = 2.0\n[publisher]\n")
        with self.assertRaises(config.ConfigError):
            config.load_config(path)

    def test_non_numeric_latitude_raises(self):
        """A non-numeric latitude value must raise ConfigError."""
        path = self._write_ini(
            "[cwop]\nstation_id = CW1\nlatitude = notanumber\nlongitude = 2.0\n[publisher]\n"
        )
        with self.assertRaises(config.ConfigError):
            config.load_config(path)

    def test_out_of_range_latitude_raises(self):
        """A latitude outside [-90, 90] must raise ConfigError."""
        path = self._write_ini(
            "[cwop]\nstation_id = CW1\nlatitude = 91\nlongitude = 2.0\n[publisher]\n"
        )
        with self.assertRaises(config.ConfigError):
            config.load_config(path)

    def test_out_of_range_longitude_raises(self):
        """A longitude outside [-180, 180] must raise ConfigError."""
        path = self._write_ini(
            "[cwop]\nstation_id = CW1\nlatitude = 1.0\nlongitude = 181\n[publisher]\n"
        )
        with self.assertRaises(config.ConfigError):
            config.load_config(path)

    def test_unset_position_raises(self):
        """The template's 0.0/0.0 position must be refused, not published as 0N 0E."""
        path = self._write_ini(
            "[cwop]\nstation_id = CW1\nlatitude = 0.0\nlongitude = 0.0\n[publisher]\n"
        )
        with self.assertRaises(config.ConfigError) as ctx:
            config.load_config(path)
        self.assertIn("latitude", str(ctx.exception))

    def test_position_on_the_equator_or_prime_meridian_is_accepted(self):
        """Only both being zero means "not set"; one zero is a real position."""
        for latitude, longitude in ((0.0, 9.45), (51.48, 0.0)):
            with self.subTest(latitude=latitude, longitude=longitude):
                cfg = config.load_config(self._write_ini(
                    f"[cwop]\nstation_id = CW1\nlatitude = {latitude}\nlongitude = {longitude}\n[publisher]\n"
                ))
                self.assertEqual((cfg["latitude"], cfg["longitude"]), (latitude, longitude))

    def test_non_integer_port_raises(self):
        """A non-integer port value must raise ConfigError."""
        path = self._write_ini(
            "[cwop]\nstation_id = CW1\nlatitude = 1.0\nlongitude = 2.0\nport = notanumber\n[publisher]\n"
        )
        with self.assertRaises(config.ConfigError):
            config.load_config(path)

    def test_interval_below_minimum_raises(self):
        """A check_interval_seconds below the allowed minimum must raise ConfigError."""
        path = self._write_ini(
            "[cwop]\nstation_id = CW1\nlatitude = 1.0\nlongitude = 2.0\n"
            "[publisher]\ncheck_interval_seconds = 1\n"
        )
        with self.assertRaises(config.ConfigError):
            config.load_config(path)

    def test_happy_path_with_defaults(self):
        """A minimal valid config file must parse station_id/latitude/longitude explicitly, with every other field defaulted."""
        path = self._write_ini("[cwop]\nstation_id = CW1234\nlatitude = 40.5\nlongitude = -73.9\n[publisher]\n")
        cfg = config.load_config(path)
        self.assertEqual(cfg["station_id"], "CW1234")
        self.assertEqual(cfg["latitude"], 40.5)
        self.assertEqual(cfg["longitude"], -73.9)
        self.assertEqual(cfg["host"], config.DEFAULT_HOST)
        self.assertEqual(cfg["port"], config.DEFAULT_PORT)
        self.assertEqual(cfg["passcode"], config.UNVERIFIED_PASSCODE)
        self.assertEqual(cfg["check_interval_seconds"], config.DEFAULT_CHECK_INTERVAL_SECONDS)

    def test_explicit_passcode_and_port_are_honored(self):
        """Explicitly-set passcode/port/host values must override their defaults."""
        path = self._write_ini(
            "[cwop]\nstation_id = N0CALL\nlatitude = 1.0\nlongitude = 2.0\n"
            "passcode = 12345\nport = 12345\nhost = other.aprs.net\n[publisher]\n"
        )
        cfg = config.load_config(path)
        self.assertEqual(cfg["passcode"], "12345")
        self.assertEqual(cfg["port"], 12345)
        self.assertEqual(cfg["host"], "other.aprs.net")


class CalcPasscodeTests(unittest.TestCase):
    """Unit tests for config.calc_passcode()."""

    def test_known_callsign_produces_stable_passcode(self):
        """The same callsign must always produce the same passcode (the algorithm is a pure function of the text)."""
        # The APRS-IS passcode algorithm is a fixed function of the base
        # callsign text; N0CALL is a commonly-cited worked example.
        self.assertEqual(config.calc_passcode("N0CALL"), config.calc_passcode("N0CALL"))
        self.assertIsInstance(config.calc_passcode("N0CALL"), int)

    def test_ssid_suffix_is_stripped(self):
        """A callsign's "-SSID" suffix must not affect the computed passcode."""
        self.assertEqual(config.calc_passcode("N0CALL"), config.calc_passcode("N0CALL-1"))
        self.assertEqual(config.calc_passcode("N0CALL"), config.calc_passcode("N0CALL-15"))

    def test_case_insensitive(self):
        """The passcode algorithm must be case-insensitive."""
        self.assertEqual(config.calc_passcode("n0call"), config.calc_passcode("N0CALL"))

    def test_result_is_within_15_bit_range(self):
        """The computed passcode must fall within the valid 15-bit range [0, 0x7FFF]."""
        passcode = config.calc_passcode("W1AW")
        self.assertGreaterEqual(passcode, 0)
        self.assertLessEqual(passcode, 0x7FFF)

    def test_different_callsigns_generally_differ(self):
        """Different callsigns must (in the common case) produce different passcodes."""
        self.assertNotEqual(config.calc_passcode("N0CALL"), config.calc_passcode("W1AW"))


class BadConfigTests(config_cases.BadConfigCases, unittest.TestCase):
    """The shared broken-config and % cases (daemons/include/tests/config_cases.py), for the CWOP publisher."""

    config_module = config
    main_module = publisher
    env_name = "CWOP_PUBLISHER"
    secret_key = "passcode"
    valid_ini = (
        "[cwop]\nhost = @HOST@\nstation_id = CW1234\npasscode = @SECRET@\nlatitude = 1\nlongitude = 2\n"
        "[publisher]\n"
    )
    good_host = "example.test"
    bad_hosts = ("a..b", "https://example.test", "two words", "x" * 64 + ".test")

    def test_port_out_of_range_raises(self):
        """A port outside 1-65535 must be refused; the socket module raises OverflowError for it."""
        for port in ("0", "-1", "65536"):
            with self.subTest(port=port), self.assertRaises(config.ConfigError):
                config.load_config(self._write_bytes(
                    self._ini().replace("[cwop]\n", f"[cwop]\nport = {port}\n").encode()))

    def test_non_ascii_login_raises_without_the_passcode(self):
        """APRS-IS lines are ASCII, so a station ID or passcode that isn't must be refused."""
        for ini in (self._ini().replace("CW1234", "CWé"), self._ini(secret="Passé")):
            with self.subTest(ini=ini):
                with self.assertRaises(config.ConfigError) as ctx:
                    config.load_config(self._write_bytes(ini.encode()))
                self.assertNotIn("Passé", str(ctx.exception))


class ConfigPathTests(unittest.TestCase):
    """Unit tests for config.config_path()."""

    def test_env_var_overrides_default(self):
        """A set SENSECAP_CWOP_PUBLISHER_CONFIG environment variable must take priority over the default path."""
        with mock.patch.dict(os.environ, {"SENSECAP_CWOP_PUBLISHER_CONFIG": "/custom.ini"}):
            self.assertEqual(config.config_path(), "/custom.ini")

    def test_default_when_unset(self):
        """With no SENSECAP_CWOP_PUBLISHER_CONFIG environment variable, config_path() must return DEFAULT_CONFIG_PATH."""
        with mock.patch.dict(os.environ, {}, clear=True):
            self.assertEqual(config.config_path(), config.DEFAULT_CONFIG_PATH)


if __name__ == "__main__":
    unittest.main()
