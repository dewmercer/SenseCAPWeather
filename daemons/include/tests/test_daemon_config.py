# daemons/include/tests/test_daemon_config.py
#
# Purpose:
#   Unit tests for daemon_config: what each kind of broken file is reported
#   as, and the address and credential checks.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
"""Tests for daemons/include/src/daemon_config.py.

The cases every daemon must pass through its own ``load_config()`` are in
``config_cases.py``; these cover the wording that tells the user where to
look, unreadable files, and the values the checks must keep accepting.
"""
import os
import tempfile
import unittest

import testutil  # noqa: F401

import daemon_config


class ReadIniTests(unittest.TestCase):
    """Unit tests for daemon_config.read_ini()."""

    def _error_for(self, contents):
        """Reads a broken file and returns the error's text.

        Args:
            contents (str): The file's text.

        Returns:
            str: The ConfigError message.
        """
        with tempfile.TemporaryDirectory() as directory:
            path = os.path.join(directory, "d.ini")
            with open(path, "w", encoding="utf-8") as handle:
                handle.write(contents)
            with self.assertRaises(daemon_config.ConfigError) as ctx:
                daemon_config.read_ini(path, "Run the installer.")
        return str(ctx.exception)

    def test_syntax_errors_name_the_line(self):
        """Each kind of syntax error must say which line to look at."""
        self.assertIn("line 1 comes before", self._error_for("stray\n[a]\n"))
        self.assertIn("line 3", self._error_for("[a]\nx = 1\nstray\n"))
        self.assertIn("line 3 repeats a key", self._error_for("[a]\nx = 1\nx = 2\n"))
        self.assertIn("line 2 repeats a [section]", self._error_for("[a]\n[a]\n"))

    def test_missing_and_unreadable_files_are_told_apart(self):
        """A missing file must give the help text; one that can't be read must say so instead."""
        with tempfile.TemporaryDirectory() as directory:
            with self.assertRaisesRegex(daemon_config.ConfigError, "Missing config file .* Run the installer"):
                daemon_config.read_ini(os.path.join(directory, "none.ini"), "Run the installer.")
            with self.assertRaisesRegex(daemon_config.ConfigError, "could not be read"):
                daemon_config.read_ini(directory, "Run the installer.")


class AddressCheckTests(unittest.TestCase):
    """The address checks must accept everything that can really be a server."""

    def test_usable_urls_are_accepted(self):
        """Ports, IP addresses, IPv6 and international host names are all valid."""
        for url in ("https://example.test/a/b.php", "http://192.168.1.5:8080", "http://[::1]:80/x",
                    "https://m\u00fcnchen.test/", "http://ntfy_server/"):
            with self.subTest(url=url):
                self.assertEqual(daemon_config.require_http_url(url, "host", "f"), url)

    def test_usable_host_names_are_accepted(self):
        """Names, single labels and both kinds of IP address are all valid."""
        for host in ("cwop.aprs.net", "localhost", "192.168.1.5", "::1", "my_broker"):
            with self.subTest(host=host):
                self.assertEqual(daemon_config.require_host_name(host, "host", "f"), host)


if __name__ == "__main__":
    unittest.main()
