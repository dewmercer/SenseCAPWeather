# daemons/include/tests/testutil.py
#
# Purpose:
#   Test setup for daemons/include: puts the shared source directory on
#   sys.path.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
"""Shared test helpers for daemons/include/tests/*.

Puts daemons/include/src on sys.path so `import daemon_logging`, etc. work
the same way here as they do for any daemon that imports these shared
modules.
"""
import os
import sys

#: Absolute path of daemons/include/src.
INCLUDE_SRC = os.path.normpath(
    os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src")
)
if INCLUDE_SRC not in sys.path:
    sys.path.insert(0, INCLUDE_SRC)
