#!/usr/bin/env bash
# daemons/notifier/scripts/notifier-restart.sh
#
# Purpose:
#   Restart the sensecap-notifier systemd service. Takes no arguments; the
#   exit status is systemctl's.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# See notifier-start.sh for why this is a thin systemctl wrapper.
#
# Usage: sudo bash notifier-restart.sh
set -euo pipefail
exec systemctl restart sensecap-notifier
