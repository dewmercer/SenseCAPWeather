#!/usr/bin/env bash
# seeed_studio/docker_build.sh
# Purpose:
#   Builds the display firmware in Espressif's Docker image, so ESP-IDF doesn't
#   need installing. CI runs it on every pull request.
# Usage: bash seeed_studio/docker_build.sh [indicator] [reterminal] [xiao75] [xiao29]
#   With none, builds all of them. Each goes in its own build-docker/ directory,
#   always from sdkconfig.defaults, so it leaves a local build and sdkconfig alone.
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
set -euo pipefail

# Espressif's image of ESP-IDF 5.3.5, for Intel and ARM. The digest fixes the exact
# image, and must change with the version.
IMAGE="espressif/idf:v5.3.5@sha256:114a9f8cde8bdc5a7e95809745b492663f7c5afe9c2821a4127ff133754fafd2"
# The repository's root.
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
# Seeed's board-support components, which only the Indicator needs; by default,
# from their repository cloned beside this one.
BSP="${SENSECAP_INDICATOR_BSP_DIR:-$REPO/../SenseCAP_Indicator_ESP32/components}"

# Builds one firmware. $1: its directory in seeed_studio/. Returns 0, or non-zero on failure.
build() {
    # The options for `docker run`. As the current user, so the files made aren't root's.
    local options=(--rm --user "$(id -u):$(id -g)" -e HOME=/tmp -v "$REPO:/project" -w "/project/seeed_studio/$1")
    if [[ "$1" == indicator ]]; then
        [[ -d "$BSP/bsp" ]] || { echo "Seeed's board-support code isn't at $BSP. See seeed_studio/FLASHING.md." >&2; return 1; }
        options+=(-v "$(cd "$BSP" && pwd):/bsp:ro" -e SENSECAP_INDICATOR_BSP_DIR=/bsp)
    fi
    echo "== $1"
    rm -rf "$REPO/seeed_studio/$1/build-docker"
    docker run "${options[@]}" "$IMAGE" idf.py -B build-docker -D SDKCONFIG=build-docker/sdkconfig build
    echo "Built seeed_studio/$1/build-docker/sensecap_weather_$1.bin"
}

# The firmwares to build.
names=("$@")
[[ ${#names[@]} -gt 0 ]] || names=(indicator reterminal xiao75 xiao29)
for name in "${names[@]}"; do
    case "$name" in
        indicator|reterminal|xiao75|xiao29) ;;
        *) echo "Unknown firmware '$name': use indicator, reterminal, xiao75 or xiao29." >&2; exit 2 ;;
    esac
done
command -v docker >/dev/null || { echo "Docker isn't installed." >&2; exit 1; }
for name in "${names[@]}"; do build "$name"; done
