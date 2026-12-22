#!/usr/bin/env bash
# daemons/publishers/weathercloud/scripts/weathercloud-publisher-stop.sh
#
# Purpose:
#   Stops the Weathercloud publisher's systemd service.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# weathercloud-publisher-stop.sh — stop the sensecap-weathercloud-publisher systemd service.
#
# See weathercloud-publisher-start.sh for why this is a thin systemctl wrapper.
# Stopping sends SIGTERM, which publisher.py's signal handler turns into a
# prompt, graceful shutdown (see _ShutdownRequested in publisher.py)
# rather than waiting out the rest of the current check interval.
#
# Usage: sudo bash weathercloud-publisher-stop.sh
set -euo pipefail
exec systemctl stop sensecap-weathercloud-publisher
