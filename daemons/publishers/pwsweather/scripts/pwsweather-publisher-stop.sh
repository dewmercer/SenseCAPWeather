#!/usr/bin/env bash
# daemons/publishers/pwsweather/scripts/pwsweather-publisher-stop.sh
#
# Purpose:
#   Stops the sensecap-pwsweather-publisher systemd service.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# pwsweather-publisher-stop.sh — stop the sensecap-pwsweather-publisher systemd service.
#
# See pwsweather-publisher-start.sh for why this is a thin systemctl wrapper.
# Stopping sends SIGTERM, which publisher.py's signal handler turns into a
# prompt, graceful shutdown (see _ShutdownRequested in publisher.py)
# rather than waiting out the rest of the current check interval.
#
# Usage: sudo bash pwsweather-publisher-stop.sh
#
# Arguments: none. Exit status: that of systemctl.
set -euo pipefail
exec systemctl stop sensecap-pwsweather-publisher
