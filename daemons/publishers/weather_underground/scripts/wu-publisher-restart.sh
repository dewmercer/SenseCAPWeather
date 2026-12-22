#!/usr/bin/env bash
# daemons/publishers/weather_underground/scripts/wu-publisher-restart.sh
#
# Purpose:
#   Restarts the sensecap-wu-publisher systemd service.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# wu-publisher-restart.sh — restart the sensecap-wu-publisher systemd service.
#
# See wu-publisher-start.sh for why this is a thin systemctl wrapper.
#
# Usage: sudo bash wu-publisher-restart.sh
#
# Arguments: none. Exit status: that of systemctl.
set -euo pipefail
exec systemctl restart sensecap-wu-publisher
