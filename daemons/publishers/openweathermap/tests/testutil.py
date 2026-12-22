# daemons/publishers/openweathermap/tests/testutil.py
#
# Purpose:
#   Shared import-path setup for the OpenWeatherMap publisher's tests.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
"""Shared test helpers for daemons/publishers/openweathermap/tests/*.

Puts this daemon's src/ and daemons/include/src on sys.path, mirroring
publisher.py's own sys.path setup, so `import config`, `import publisher`,
etc. work the same way here as in the daemon itself.
"""
import os
import sys

#: Absolute path of this tests/ directory.
_TESTS_DIR = os.path.dirname(os.path.abspath(__file__))
#: This daemon's src/ directory.
OPENWEATHERMAP_SRC = os.path.normpath(os.path.join(_TESTS_DIR, "..", "src"))
#: The shared daemons/include/src directory.
INCLUDE_SRC = os.path.normpath(os.path.join(_TESTS_DIR, "..", "..", "..", "include", "src"))
for path in (OPENWEATHERMAP_SRC, INCLUDE_SRC):
    if path not in sys.path:
        sys.path.insert(0, path)
