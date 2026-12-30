#!/bin/bash
# seeed_studio/shared/host_tests/run.sh
# Purpose:
#   Builds and runs the displays' host-side tests, with the host's C compiler
#   and no ESP-IDF. In order: the calculations and translations (test_format.c);
#   the Indicator's link to its indoor sensors (test_sensor.c); then, with a simulated ESP-IDF (fake/), Wi-Fi, saved settings and the
#   weather services; then the e-paper displays' own rules; and last, every page
#   of every e-paper display drawn with made-up data.
#   Usage: bash seeed_studio/shared/host_tests/run.sh [DIRECTORY]
#   With DIRECTORY, the reTerminal's pages are kept there as PNG files (needs
#   Pillow) and the web pages as HTML, and the 7.5-inch kit's in DIRECTORY/xiao75.
#   Needs cJSON's source: CJSON_DIR if set, else ESP-IDF's copy, else the
#   system's libcjson (Debian/Ubuntu: libcjson-dev). Without it, only the tests
#   that don't need it run, and the script fails unless SKIP_WITHOUT_CJSON=1.
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
set -euo pipefail
# Arguments: [DIRECTORY], created if missing. Exit status: 0 if every test passes; non-zero otherwise.
# This script's directory, seeed_studio/, and the code under test, absolute.
here="$(cd "$(dirname "$0")" && pwd)"
top="$(cd "$here/../.." && pwd)"
core="$top/shared/weather_core"
epaper="$top/shared/epaper_app"
web="$top/shared/device_web"
# Temporary build directory, removed on exit.
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT

# ESP-IDF's headers, each replaced by fake/fake_idf.h.
for header in esp_crt_bundle esp_err esp_event esp_heap_caps esp_http_client esp_log esp_netif esp_netif_sntp \
    esp_random esp_sntp esp_timer esp_wifi freertos/FreeRTOS freertos/event_groups freertos/semphr freertos/task mbedtls/base64 \
    nvs nvs_flash; do
    mkdir -p "$(dirname "$out/idf/$header.h")"
    echo '#include "fake_idf.h"' > "$out/idf/$header.h"
done

# Compiler flags for all of the code; the sanitizers catch stray reads and writes.
flags=(-DI18N_CHINESE=1 -Wall -Wextra -Werror -std=c11 -D_DEFAULT_SOURCE -g -fsanitize=address,undefined
    -I"$here" -I"$here/fake" -I"$out/idf" -I"$core" -I"$web" -I"$epaper" -I"$top")

# Builds a program into $out. $1: its name, and its source's. $2...: other sources and arguments.
build() {
    local name="$1"
    shift
    cc "${flags[@]}" -o "$out/$name" "$here/$name.c" "$@" -lm
}

# The Indicator's translations and calculations don't include Chinese, so check them without it too.
for language_flags in -DI18N_CHINESE=1 -UI18N_CHINESE; do
    build test_format "$language_flags" "$core"/format/{astronomy,day_records,derived,i18n,i18n_strings,i18n_strings_zh}.c \
        "$core"/format/{wind_arrows,wind_rose}.c "$core/net/retry.c"
    "$out/test_format"
done
build test_sensor -I"$top/indicator/main" "$top"/indicator/main/sensor/{cobs,frame_reader}.c
"$out/test_sensor"
build test_wifi "$here/fake/fake_idf.c" "$core"/net/{retry,wifi}.c
"$out/test_wifi"

# Where cJSON.c is, if a source copy exists.
cjson="${CJSON_DIR:-${IDF_PATH:-$HOME/esp/esp-idf}/components/json/cJSON}"
if [[ -f "$cjson/cJSON.c" ]]; then
    cc -c -o "$out/cJSON.o" "$cjson/cJSON.c"
    # Compiler arguments that make cJSON available.
    cjson_args=("-I$cjson" "$out/cJSON.o")
elif [[ -f /usr/include/cjson/cJSON.h ]]; then
    cjson_args=(-I/usr/include/cjson -lcjson)
elif [[ "${SKIP_WITHOUT_CJSON:-}" == 1 ]]; then
    echo "cJSON not found: skipped the tests of the network, saved settings and pages."
    exit 0
else
    echo "cJSON not found: set CJSON_DIR or IDF_PATH, or install libcjson-dev." >&2
    exit 1
fi

# Everything that saves or fetches something, with the simulated ESP-IDF.
device=("$here/fake/fake_idf.c" "$core"/format/*.c "$core"/net/{air_quality_client,history_cache,http,sensecap_client,station,time_sync}.c
    "$core"/storage/*.c "$epaper"/format/*.c "$epaper"/model/*.c "$epaper"/net/{forecast_client,nws_alerts_client}.c
    "$epaper/storage/settings.c" "$web"/{model,storage}/*.c "$web"/{net/station_check,ui/html}.c "$top"/indicator/main/storage/*.c
    "$top/indicator/main/ui/web_settings.c")
build test_storage -I"$top/indicator/main" "${device[@]}" "${cjson_args[@]}"
"$out/test_storage"
build test_network -I"$top/indicator/main" "${device[@]}" "${cjson_args[@]}"
"$out/test_network"

# Everything that decides or draws something, for every e-paper display.
pages=("$core"/format/*.c "$web"/{model,ui}/*.c "$epaper"/format/*.c "$epaper"/model/*.c "$epaper"/ui/*.c "$epaper"/fonts/*.c
    "$epaper/third_party/qrcodegen/qrcodegen.c" "$top"/{reterminal,xiao75}/main/profile.c "$here/fake/unit_store.c")
build test_model "${pages[@]}" "${cjson_args[@]}"
"$out/test_model"
build preview "${pages[@]}" "${cjson_args[@]}"

# Draws one display's pages. $1: its name, for preview.c. $2: where to keep them, or "" not to.
draw() {
    mkdir "$out/$1"
    "$out/preview" "$out/$1" "$1"
    [[ -n "$2" ]] || return 0
    mkdir -p "$2"
    python3 -c 'import pathlib, sys
from PIL import Image
for page in sorted(pathlib.Path(sys.argv[1]).glob("*.ppm")):
    Image.open(page).save(pathlib.Path(sys.argv[2], page.stem + ".png"))' "$out/$1" "$2"
    cp "$out/$1"/*.{html,bmp} "$2"
    echo "pages written to $2"
}
draw reterminal "${1:-}"
draw xiao75 "${1:+$1/xiao75}"
