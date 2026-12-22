#!/usr/bin/env bash
# daemons/publishers/pwsweather/scripts/pwsweather-publisher-restart.sh
#
# Purpose:
#   Restarts the sensecap-pwsweather-publisher systemd service.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# pwsweather-publisher-restart.sh — restart the sensecap-pwsweather-publisher systemd service.
#
# See pwsweather-publisher-start.sh for why this is a thin systemctl wrapper.
#
# Usage: sudo bash pwsweather-publisher-restart.sh
#
# Arguments: none. Exit status: that of systemctl.
set -euo pipefail
exec systemctl restart sensecap-pwsweather-publisher
