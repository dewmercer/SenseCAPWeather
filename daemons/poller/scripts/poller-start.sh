#!/usr/bin/env bash
# daemons/poller/scripts/poller-start.sh
#
# Purpose:
#   Start the sensecap-poller systemd service. Takes no arguments; the exit
#   status is systemctl's.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# Thin wrapper around systemctl (this daemon runs under systemd once
# installed — see daemons/poller/installer/sensecap-poller.service — so
# starting/stopping/restarting it is really systemd's job; these scripts
# exist to give it the well-known single-purpose entry points that
# daemons/REQUIREMENTS.md's "Status Reporting" section asks for).
#
# Usage: sudo bash poller-start.sh
set -euo pipefail
exec systemctl start sensecap-poller
