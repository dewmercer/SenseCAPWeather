#!/usr/bin/env bash
# daemons/poller/scripts/poller-restart.sh
#
# Purpose:
#   Restart the sensecap-poller systemd service. Takes no arguments; the
#   exit status is systemctl's.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# See poller-start.sh for why this is a thin systemctl wrapper.
#
# Usage: sudo bash poller-restart.sh
set -euo pipefail
exec systemctl restart sensecap-poller
