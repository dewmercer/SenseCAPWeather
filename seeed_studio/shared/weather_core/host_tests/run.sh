#!/bin/bash
# seeed_studio/shared/weather_core/host_tests/run.sh
# Purpose:
#   Builds and runs the shared library's host-side unit tests (pure
#   modules only; no ESP-IDF required). Usage: bash seeed_studio/shared/weather_core/host_tests/run.sh
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
set -euo pipefail
# Arguments: none. Exit status: 0 if every test passes; non-zero if compilation
# or a test fails.
# This script's directory, absolute.
here="$(cd "$(dirname "$0")" && pwd)"
# The library under test.
core="$here/.."
# Temporary build directory, removed on exit.
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
cc -Wall -Wextra -Werror -std=c11 -D_DEFAULT_SOURCE -I"$here/stub" -I"$core" -o "$out/test_format" \
    "$here/test_format.c" "$core/format/astronomy.c" "$core/format/derived.c" \
    "$core/format/wind_rose.c" "$core/format/wind_arrows.c" "$core/format/day_records.c" \
    "$core/format/i18n.c" "$core/format/i18n_strings.c" "$core/format/iso_time.c" "$core/net/retry.c" -lm
"$out/test_format"
