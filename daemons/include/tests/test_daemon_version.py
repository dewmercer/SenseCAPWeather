# daemons/include/tests/test_daemon_version.py
#
# Purpose:
#   Unit tests for daemon_version, including that every daemon reports it.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
"""Tests for daemons/include/src/daemon_version.py."""
import glob
import os
import re
import subprocess
import sys
import unittest

import testutil

import daemon_version

#: Absolute path of daemons/.
DAEMONS_DIR = os.path.normpath(os.path.join(testutil.INCLUDE_SRC, "..", ".."))
#: The Mac app's project, which holds the apps' version. Only in a repo checkout.
MAC_PROJECT = os.path.join(DAEMONS_DIR, "..", "macos", "project.yml")


class VersionTests(unittest.TestCase):
    """Unit tests for daemon_version."""

    @unittest.skipUnless(os.path.exists(MAC_PROJECT), "needs the whole repository")
    def test_matches_the_apps(self):
        """The daemons' version must be bumped along with the apps'."""
        with open(MAC_PROJECT, encoding="utf-8") as handle:
            app_version = re.search(r'MARKETING_VERSION: "([^"]+)"', handle.read()).group(1)
        self.assertEqual(daemon_version.VERSION, app_version)

    def test_every_daemon_prints_its_version(self):
        """Each daemon's --version prints its unit name and the version, and exits with 0."""
        units = glob.glob(os.path.join(DAEMONS_DIR, "**", "installer", "*.service"), recursive=True)
        self.assertTrue(units)
        for unit in units:
            name = os.path.basename(unit)[: -len(".service")]
            source = os.path.join(os.path.dirname(unit), "..", "src")
            script = next(
                path for path in (os.path.join(source, f) for f in ("poller.py", "notifier.py", "publisher.py"))
                if os.path.exists(path)
            )
            with self.subTest(daemon=name):
                result = subprocess.run(
                    [sys.executable, script, "--version"], capture_output=True, text=True, timeout=30, check=False
                )
                self.assertEqual((result.returncode, result.stdout), (0, f"{name} {daemon_version.VERSION}\n"), result.stderr)


if __name__ == "__main__":
    unittest.main()
