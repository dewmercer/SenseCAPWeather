#!/usr/bin/env bash
# daemons/poller/scripts/poller-stop.sh
#
# Purpose:
#   Stop the sensecap-poller systemd service. Takes no arguments; the exit
#   status is systemctl's.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# See poller-start.sh for why this is a thin systemctl wrapper. Stopping
# sends SIGTERM, which poller.py's signal handler turns into a prompt,
# graceful shutdown (see _ShutdownRequested in poller.py) rather than
# waiting out the rest of the current poll interval.
#
# Usage: sudo bash poller-stop.sh
set -euo pipefail
exec systemctl stop sensecap-poller
