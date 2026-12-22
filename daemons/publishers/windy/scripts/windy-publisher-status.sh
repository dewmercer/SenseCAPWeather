#!/usr/bin/env bash
# daemons/publishers/windy/scripts/windy-publisher-status.sh
#
# Purpose:
#   Shows the sensecap-windy-publisher systemd status and the daemon's
#   recorded metrics.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# windy-publisher-status.sh — report the sensecap-windy-publisher daemon's status.
#
# Combines two views, both required by daemons/REQUIREMENTS.md's "Status
# Reporting" section — see daemons/poller/scripts/poller-status.sh for the
# full reasoning, mirrored here exactly:
#   1. `systemctl status` — is the process itself currently running.
#   2. status_report.py — this daemon's own recorded metrics (last
#      started, last error and its detail, HTTP request counts, time
#      since the last successful/failed publish attempt). Reads
#      /var/tmp/sensecap-windy-publisher.status.json directly, so this half
#      of the report still works even if the service is currently stopped
#      or has crashed.
#
# Usage: bash windy-publisher-status.sh   (no sudo needed — both sources are
#                                        world-readable)
#
# Arguments: none. Exit status: that of status_report.py (0 if a status was
# recorded, 1 if not).
set -euo pipefail

# Absolute path of the directory holding this script.
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# Absolute path of this daemon's src/ directory.
SRC_DIR="$(cd "$SCRIPT_DIR/../src" && pwd)"

echo "== systemd service status =="
systemctl status sensecap-windy-publisher --no-pager || true

echo
echo "== recorded daemon status =="
python3 "$SRC_DIR/status_report.py"
