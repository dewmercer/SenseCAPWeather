#!/bin/bash
# seeed_studio/shared/epaper_app/host_tests/run.sh
# Purpose:
#   Builds and runs the e-paper displays' host-side unit tests (pure modules
#   only; no ESP-IDF toolchain), and draws every page with made-up data to
#   check that none of them crashes.
#   Usage: bash seeed_studio/shared/epaper_app/host_tests/run.sh [DIRECTORY]
#   Everything is built twice: for the reTerminal, and for the black-and-white
#   kit in seeed_studio/xiao75/. With DIRECTORY, the pages are kept there as PNG files (needs
#   Pillow), the kit's in DIRECTORY/xiao75, and the web settings page as HTML.
#   Needs cJSON's source: CJSON_DIR if set, else ESP-IDF's copy, else the
#   system's libcjson (Debian/Ubuntu: libcjson-dev).
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
set -euo pipefail
# Arguments: [DIRECTORY], created if missing. Exit status: 0 if every test passes; non-zero otherwise.
# This script's directory, absolute.
here="$(cd "$(dirname "$0")" && pwd)"
# The application, the library it shares with the Indicator, and the firmwares' directory.
app="$here/.."
core="$here/../../weather_core"
firmwares="$here/../../.."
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
# Compiler flags for our own code; the sanitizers catch stray writes.
flags=(-DI18N_CHINESE=1 -Wall -Wextra -Werror -std=c11 -D_DEFAULT_SOURCE -g -fsanitize=address,undefined
    -I"$here/stub" -I"$app" -I"$core")
# Sources both programs use.
sources=("$app"/format/*.c "$app"/model/{captive_dns,charts,page_order,prefs,schedule,sensor_math,snapshot,tiles,web_form}.c "$app"/ui/*.c "$app"/fonts/*.c "$app"/third_party/qrcodegen/qrcodegen.c
    "$core"/format/{astronomy,day_records,derived,feels_like,i18n,i18n_strings,i18n_strings_zh,iso_time,measurement,station_health}.c
    "$core"/format/{trend,unit_conversion,unit_preferences,wind_arrows,wind_rose}.c "$here/stub/unit_store_stub.c")
# Builds, tests and draws one board's build.
# $1: the board's directory in seeed_studio/.
# $2: where its pictures are kept, or "" not to keep them.
build_and_draw() {
    local board="-I$firmwares/$1/components/epaper_board"
    local keep="$2"
    cc "${flags[@]}" "$board" -o "$out/test_model" "$here/test_model.c" "${sources[@]}" "${cjson_args[@]}" -lm
    "$out/test_model"

    cc "${flags[@]}" "$board" -o "$out/preview" "$here/preview.c" "${sources[@]}" "${cjson_args[@]}" -lm
    rm -rf "$out/pages"
    mkdir "$out/pages"
    "$out/preview" "$out/pages"
    if [[ -n "$keep" ]]; then
        mkdir -p "$keep"
        python3 -c 'import pathlib, sys
from PIL import Image
for page in sorted(pathlib.Path(sys.argv[1]).glob("*.ppm")):
    Image.open(page).save(pathlib.Path(sys.argv[2], page.stem + ".png"))' "$out/pages" "$keep"
        cp "$out"/pages/*.{html,bmp} "$keep"
        echo "pages written to $keep"
    fi
}

# The reTerminal, then the black-and-white 7.5" kit (seeed_studio/xiao75/), which shares these sources.
build_and_draw reterminal "${1:-}"
build_and_draw xiao75 "${1:+$1/xiao75}"
