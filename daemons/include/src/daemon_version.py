#!/usr/bin/env python3
# daemons/include/src/daemon_version.py
#
# Purpose:
#   The version number of every daemon, and the --version option they share.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
"""The daemons' version number.

There is one number because the daemons are always installed as a set: each
``install.sh`` copies all of ``daemons/``. It restarts only its own daemon
though, so another can still be running the version it started with. That is
why ``daemon_status`` records the version at each start.
"""

#: Version of all the daemons, as ``major.minor.patch``. The same as the apps'
#: (``MARKETING_VERSION`` in ``macos/project.yml``), so bump them together;
#: ``daemons/include/tests/test_daemon_version.py`` fails if they differ.
VERSION = "1.5.0"


def add_version_argument(parser, daemon_name):
    """Adds ``--version``, which prints the name and version and exits with 0.

    Args:
        parser (argparse.ArgumentParser): The daemon's command-line parser.
        daemon_name (str): The daemon's ``DAEMON_NAME``.
    """
    parser.add_argument(
        "--version", action="version", version=f"{daemon_name} {VERSION}",
        help="Print the version and exit.",
    )
