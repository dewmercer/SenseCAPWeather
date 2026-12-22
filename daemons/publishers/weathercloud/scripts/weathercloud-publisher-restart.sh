#!/usr/bin/env bash
# daemons/publishers/weathercloud/scripts/weathercloud-publisher-restart.sh
#
# Purpose:
#   Restarts the Weathercloud publisher's systemd service.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# weathercloud-publisher-restart.sh — restart the sensecap-weathercloud-publisher systemd service.
#
# See weathercloud-publisher-start.sh for why this is a thin systemctl wrapper.
#
# Usage: sudo bash weathercloud-publisher-restart.sh
set -euo pipefail
exec systemctl restart sensecap-weathercloud-publisher
