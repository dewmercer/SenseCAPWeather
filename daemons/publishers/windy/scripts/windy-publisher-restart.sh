#!/usr/bin/env bash
# daemons/publishers/windy/scripts/windy-publisher-restart.sh
#
# Purpose:
#   Restarts the sensecap-windy-publisher systemd service.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# windy-publisher-restart.sh — restart the sensecap-windy-publisher systemd service.
#
# See windy-publisher-start.sh for why this is a thin systemctl wrapper.
#
# Usage: sudo bash windy-publisher-restart.sh
#
# Arguments: none. Exit status: that of systemctl.
set -euo pipefail
exec systemctl restart sensecap-windy-publisher
