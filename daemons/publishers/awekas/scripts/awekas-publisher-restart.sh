#!/usr/bin/env bash
# daemons/publishers/awekas/scripts/awekas-publisher-restart.sh
#
# Purpose:
#   Restarts the AWEKAS publisher's systemd service.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# awekas-publisher-restart.sh — restart the sensecap-awekas-publisher systemd service.
#
# See awekas-publisher-start.sh for why this is a thin systemctl wrapper.
#
# Usage: sudo bash awekas-publisher-restart.sh
set -euo pipefail
exec systemctl restart sensecap-awekas-publisher
