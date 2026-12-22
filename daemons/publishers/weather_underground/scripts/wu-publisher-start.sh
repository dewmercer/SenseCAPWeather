#!/usr/bin/env bash
# daemons/publishers/weather_underground/scripts/wu-publisher-start.sh
#
# Purpose:
#   Starts the sensecap-wu-publisher systemd service.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# wu-publisher-start.sh — start the sensecap-wu-publisher systemd service.
#
# Thin wrapper around systemctl (this daemon runs under systemd once
# installed — see daemons/publishers/weather_underground/installer/
# sensecap-wu-publisher.service — so starting/stopping/restarting it is
# really systemd's job; these scripts exist to give it the well-known
# single-purpose entry points that daemons/REQUIREMENTS.md's "Status
# Reporting" section asks for). Mirrors daemons/poller/scripts/
# poller-start.sh exactly, one service name apart.
#
# Usage: sudo bash wu-publisher-start.sh
#
# Arguments: none. Exit status: that of systemctl.
set -euo pipefail
exec systemctl start sensecap-wu-publisher
