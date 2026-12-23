# daemons/notifier/tests/testutil.py
#
# Purpose:
#   Test setup for the notifier: puts its source and the shared source
#   directories on sys.path.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
"""Shared test helpers for daemons/notifier/tests/*.

Puts this daemon's src/ and daemons/include/src on sys.path, mirroring
notifier.py's own sys.path setup, so `import config`, `import notifier`,
etc. work the same way here as in the daemon itself.
"""
import os
import sys

#: Absolute path of this tests directory.
_TESTS_DIR = os.path.dirname(os.path.abspath(__file__))
#: Absolute path of the notifier's source directory.
NOTIFIER_SRC = os.path.normpath(os.path.join(_TESTS_DIR, "..", "src"))
#: Absolute path of daemons/include/src.
INCLUDE_SRC = os.path.normpath(os.path.join(_TESTS_DIR, "..", "..", "include", "src"))
for path in (NOTIFIER_SRC, INCLUDE_SRC):
    if path not in sys.path:
        sys.path.insert(0, path)
#: The shared tests' directory, for config_cases. Appended, not inserted, so
#: this daemon's own testutil keeps precedence over the one in there.
INCLUDE_TESTS = os.path.normpath(os.path.join(INCLUDE_SRC, "..", "tests"))
if INCLUDE_TESTS not in sys.path:
    sys.path.append(INCLUDE_TESTS)
