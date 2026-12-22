#!/usr/bin/env bash
# daemons/publishers/openweathermap/scripts/owm-publisher-stop.sh
#
# Purpose:
#   Stops the OpenWeatherMap publisher's systemd service.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# owm-publisher-stop.sh — stop the sensecap-owm-publisher systemd service.
#
# See owm-publisher-start.sh for why this is a thin systemctl wrapper.
# Stopping sends SIGTERM, which publisher.py's signal handler turns into a
# prompt, graceful shutdown (see _ShutdownRequested in publisher.py)
# rather than waiting out the rest of the current check interval.
#
# Usage: sudo bash owm-publisher-stop.sh
set -euo pipefail
exec systemctl stop sensecap-owm-publisher
