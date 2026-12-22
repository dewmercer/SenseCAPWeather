#!/usr/bin/env bash
# daemons/publishers/cwop/scripts/cwop-publisher-restart.sh
#
# Purpose:
#   Restarts the sensecap-cwop-publisher systemd service.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# cwop-publisher-restart.sh — restart the sensecap-cwop-publisher systemd service.
#
# See cwop-publisher-start.sh for why this is a thin systemctl wrapper.
#
# Usage: sudo bash cwop-publisher-restart.sh
#
# Arguments: none. Exit status: that of systemctl.
set -euo pipefail
exec systemctl restart sensecap-cwop-publisher
