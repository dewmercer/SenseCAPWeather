#!/bin/bash
# reterminal/host_tests/run.sh
# Purpose:
#   Builds and runs the reTerminal firmware's host-side unit tests (pure modules
#   only; no ESP-IDF toolchain), and draws every page with made-up data to
#   check that none of them crashes.
#   Usage: bash reterminal/host_tests/run.sh [DIRECTORY]
#   With DIRECTORY, the pages are kept there as PNG files (needs Pillow),
#   and the web settings page as HTML.
#   Needs cJSON's source: CJSON_DIR if set, else ESP-IDF's copy, else the
#   system's libcjson (Debian/Ubuntu: libcjson-dev).
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
set -euo pipefail
# Arguments: [DIRECTORY], created if missing. Exit status: 0 if every test passes; non-zero otherwise.
# This script's directory, absolute.
here="$(cd "$(dirname "$0")" && pwd)"
# The firmware's own sources, and the Indicator sources it shares.
main="$here/../main"
shared="$here/../../indicator/main"
# Temporary build directory, removed on exit.
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
# Where cJSON.c is, if a source copy exists.
cjson="${CJSON_DIR:-${IDF_PATH:-$HOME/esp/esp-idf}/components/json/cJSON}"
if [[ -f "$cjson/cJSON.c" ]]; then
    cc -c -o "$out/cJSON.o" "$cjson/cJSON.c"
    # Compiler arguments that make cJSON available.
    cjson_args=("-I$cjson" "$out/cJSON.o")
elif [[ -f /usr/include/cjson/cJSON.h ]]; then
    cjson_args=(-I/usr/include/cjson -lcjson)
else
    echo "cJSON not found: set CJSON_DIR or IDF_PATH, or install libcjson-dev." >&2
    exit 1
fi
# Compiler flags for the firmware's own code; the sanitizers catch stray writes.
flags=(-DI18N_CHINESE=1 -Wall -Wextra -Werror -std=c11 -D_DEFAULT_SOURCE -g -fsanitize=address,undefined
    -I"$here/stub" -I"$main" -I"$main/compat" -I"$shared")
# Sources both programs use.
sources=("$main"/format/*.c "$main"/model/{captive_dns,charts,page_order,prefs,schedule,sensor_math,snapshot,tiles,web_form}.c "$main"/ui/*.c "$main"/fonts/*.c "$main"/third_party/qrcodegen/qrcodegen.c
    "$shared"/format/{astronomy,day_records,derived,feels_like,i18n,i18n_strings,measurement,station_health}.c
    "$shared"/format/{trend,unit_conversion,unit_preferences,wind_arrows,wind_rose}.c "$here/stub/unit_store_stub.c")
cc "${flags[@]}" -o "$out/test_model" "$here/test_model.c" "${sources[@]}" "${cjson_args[@]}" -lm
"$out/test_model"

cc "${flags[@]}" -o "$out/preview" "$here/preview.c" "${sources[@]}" "${cjson_args[@]}" -lm
mkdir "$out/pages"
"$out/preview" "$out/pages"
if [[ $# -gt 0 ]]; then
    mkdir -p "$1"
    python3 -c 'import pathlib, sys
from PIL import Image
for page in sorted(pathlib.Path(sys.argv[1]).glob("*.ppm")):
    Image.open(page).save(pathlib.Path(sys.argv[2], page.stem + ".png"))' "$out/pages" "$1"
    cp "$out"/pages/*.{html,bmp} "$1"
    echo "pages written to $1"
fi
