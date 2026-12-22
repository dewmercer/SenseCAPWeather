#!/usr/bin/env bash
# daemons/notifier/scripts/notifier-status.sh
#
# Purpose:
#   Report the sensecap-notifier daemon's status: the systemd service state
#   followed by the daemon's own recorded metrics. Takes no arguments; exits
#   with status_report.py's status (0 status recorded, 1 none yet).
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# Combines two views, both required by daemons/REQUIREMENTS.md's "Status
# Reporting" section — see daemons/poller/scripts/poller-status.sh for the
# full reasoning, mirrored here exactly:
#   1. `systemctl status` — is the process itself currently running.
#   2. status_report.py — this daemon's own recorded metrics (last
#      started, last error and its detail, HTTP request counts, time
#      since the last successful/failed publish attempt). Reads
#      /var/tmp/sensecap-notifier.status.json directly, so this half
#      of the report still works even if the service is currently stopped
#      or has crashed.
#
# Usage: bash notifier-status.sh   (no sudo needed — both sources are
#                                        world-readable)
set -euo pipefail

# Directory holding this script.
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# The daemon's source directory, holding status_report.py.
SRC_DIR="$(cd "$SCRIPT_DIR/../src" && pwd)"

echo "== systemd service status =="
systemctl status sensecap-notifier --no-pager || true

echo
echo "== recorded daemon status =="
python3 "$SRC_DIR/status_report.py"
