#!/usr/bin/env bash
# daemons/publishers/windy/scripts/windy-publisher-start.sh
#
# Purpose:
#   Starts the sensecap-windy-publisher systemd service.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# windy-publisher-start.sh — start the sensecap-windy-publisher systemd service.
#
# Thin wrapper around systemctl (this daemon runs under systemd once
# installed — see daemons/publishers/windy/installer/
# sensecap-windy-publisher.service — so starting/stopping/restarting it is
# really systemd's job; these scripts exist to give it the well-known
# single-purpose entry points that daemons/REQUIREMENTS.md's "Status
# Reporting" section asks for). Mirrors daemons/poller/scripts/
# poller-start.sh exactly, one service name apart.
#
# Usage: sudo bash windy-publisher-start.sh
#
# Arguments: none. Exit status: that of systemctl.
set -euo pipefail
exec systemctl start sensecap-windy-publisher
