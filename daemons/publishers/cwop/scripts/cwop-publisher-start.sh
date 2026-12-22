#!/usr/bin/env bash
# daemons/publishers/cwop/scripts/cwop-publisher-start.sh
#
# Purpose:
#   Starts the sensecap-cwop-publisher systemd service.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# cwop-publisher-start.sh — start the sensecap-cwop-publisher systemd service.
#
# Thin wrapper around systemctl (this daemon runs under systemd once
# installed — see daemons/publishers/cwop/installer/
# sensecap-cwop-publisher.service — so starting/stopping/restarting it is
# really systemd's job; these scripts exist to give it the well-known
# single-purpose entry points that daemons/REQUIREMENTS.md's "Status
# Reporting" section asks for). Mirrors daemons/publishers/
# weather_underground/scripts/wu-publisher-start.sh exactly, one service
# name apart.
#
# Usage: sudo bash cwop-publisher-start.sh
#
# Arguments: none. Exit status: that of systemctl.
set -euo pipefail
exec systemctl start sensecap-cwop-publisher
