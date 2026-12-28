#!/bin/bash
# seeed_studio/indicator/host_tests/run.sh
# Purpose:
#   Builds and runs the Indicator's host-side unit tests (pure-maths
#   modules only; no ESP-IDF required). Usage: bash seeed_studio/indicator/host_tests/run.sh
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
set -euo pipefail
# Arguments: none. Exit status: 0 if every test passes; non-zero if compilation
# or a test fails.
# This script's directory, absolute.
here="$(cd "$(dirname "$0")" && pwd)"
# The firmware sources under test.
main="$here/../main"
# Temporary build directory, removed on exit.
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
cc -Wall -Wextra -Werror -std=c11 -D_DEFAULT_SOURCE -I"$here/stub" -I"$main" -o "$out/test_format" \
    "$here/test_format.c" "$main/format/astronomy.c" "$main/format/derived.c" \
    "$main/format/wind_rose.c" "$main/format/wind_arrows.c" "$main/format/day_records.c" \
    "$main/format/i18n.c" "$main/format/i18n_strings.c" "$main/net/retry.c" -lm
"$out/test_format"
