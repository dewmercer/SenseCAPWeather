#!/usr/bin/env bash
# daemons/notifier/scripts/notifier-start.sh
#
# Purpose:
#   Start the sensecap-notifier systemd service. Takes no arguments; the
#   exit status is systemctl's.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# Thin wrapper around systemctl (this daemon runs under systemd once
# installed — see daemons/notifier/installer/
# sensecap-notifier.service — so starting/stopping/restarting it is
# really systemd's job; these scripts exist to give it the well-known
# single-purpose entry points that daemons/REQUIREMENTS.md's "Status
# Reporting" section asks for). Mirrors daemons/poller/scripts/
# poller-start.sh exactly, one service name apart.
#
# Usage: sudo bash notifier-start.sh
set -euo pipefail
exec systemctl start sensecap-notifier
