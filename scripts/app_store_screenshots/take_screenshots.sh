#!/bin/bash
# scripts/app_store_screenshots/take_screenshots.sh
#
# Purpose:
#   Takes App Store screenshots of the iPhone, iPad, Apple Watch and Mac apps,
#   and records App Store preview videos of the iPhone and iPad apps, at sizes
#   App Store Connect accepts, into screenshots/ at the repo root (checked in).
#   Each device's earlier screenshots and preview are deleted first.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# The previews (screenshots/app-previews/<device>.mp4) are 15-30 second
# videos of ScreenshotMode's scripted tour (SCREENSHOT_DEMO): first launch
# (the setup guide, then the sign-in form filled in with stand-in values),
# then the dashboard, station cards, a history chart and both forecasts.
# They're recorded with `simctl io recordVideo` and re-encoded with ffmpeg
# (H.264, 30 fps, with a silent stereo AAC track) at App Store Connect's
# preview sizes.
#
# The apps are Debug builds launched with ScreenshotMode's environment
# variables (see ios/SenseCAP_Weather/Models/ScreenshotMode.swift): real
# readings from your station, but with the station placed in Seattle, so the
# forecasts, alerts, air quality, Sun & Moon and radar show Seattle rather
# than where the station really is. Nothing is saved on the simulators or the
# Mac: credentials and units are passed in for each launch only.
#
# Usage: bash scripts/app_store_screenshots/take_screenshots.sh [iphone|ipad|watch|mac ...]
#   With no arguments, does all four. iphone and ipad also record the preview. Captioned copies (English captions, from
#   caption.py) go to screenshots/captioned/<device>/.
#
# Credentials come from SCREENSHOT_EUI / SCREENSHOT_API_ID / SCREENSHOT_API_KEY
# if set, else from the Mac app's widget config (which holds the Mac app's
# saved credentials), else from apache/config/config.ini. Needs Xcode with the
# runtimes named below (the iPhone simulator is created if missing), Python 3
# with Pillow for the captions, and ffmpeg for the previews.

set -euo pipefail

# Repo root.
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
# Where screenshots are written.
OUT="$REPO/screenshots"
# The bare Mac window captures caption.py builds the captioned Mac shots from:
# an intermediate step, so they stay in the gitignored build/ folder.
MAC_WINDOWS="$REPO/build/screenshot-mac-windows"
# Xcode derived-data directory for these builds.
DERIVED="${SCREENSHOT_DERIVED_DATA:-$REPO/build/screenshot-derived-data}"
# Where the preview videos go (checked in), and the raw simulator recordings
# they're cut from (gitignored, kept for re-cutting).
PREVIEWS="$OUT/app-previews"
PREVIEW_RAW="$REPO/build/app-preview-recordings"

# Where the screenshots put the station: Seattle (downtown, near Pike Place).
# Station latitude, decimal degrees (-90 to 90).
LATITUDE=47.6097
# Station longitude, decimal degrees (-180 to 180).
LONGITUDE=-122.3422
# Station name shown in the screenshots.
STATION_NAME="Seattle"

# Launch arguments: US English with 12-hour times, and the US units, with mph
# rather than the apps' default knots. Arguments override saved settings for
# that launch only; nothing is written.
LAUNCH_ARGS=(-AppleLanguages "(en)" -AppleLocale en_US -AppleICUForce24HourTime NO
             -unitTemperature fahrenheit -unitPressure inHg -unitSpeed mph)

# Simulators: iPhone 6.3" with Dynamic Island (1206x2622), iPad 13" (2064x2752),
# Watch 44mm (368x448).
# iPhone simulator name.
IPHONE_SIM="iPhone 17 Pro"
# The iPhone simulator's device type, used to create it when it's missing.
IPHONE_DEVICE_TYPE="com.apple.CoreSimulator.SimDeviceType.iPhone-17-Pro"
# iPad simulator name.
IPAD_SIM="iPad Pro 13-inch (M5)"
# iOS simulator runtime.
IOS_RUNTIME="iOS 26.5"
# Watch simulator name.
WATCH_SIM="Apple Watch Series 4 (44mm)"
# watchOS simulator runtime.
WATCH_RUNTIME="watchOS 10.5"

# The Mac window's content size in points: at 2x, 2520x1560 pixels, which
# fills a 2880x1800 screenshot with a margin around it.
MAC_WINDOW_SIZE=1260x732

# Bundle ID of the iOS app.
IOS_BUNDLE_ID="org.davemercer.sensecapweather"
# Bundle ID of the watch app.
WATCH_BUNDLE_ID="org.davemercer.sensecapweather.watchkitapp"

# Seconds to wait after launch for the app to load its data before capturing.
LOAD_WAIT=12

# Seconds to record after launching the preview tour (about 26 of tour, plus
# however long SenseCAP and the forecasts take to load).
PREVIEW_RECORD_SECONDS=31
# Seconds cut from the start of each preview: the launch animation.
PREVIEW_LEAD_IN=1.0
# Longest preview kept, in seconds (App Store Connect allows 15 to 30).
PREVIEW_MAX_SECONDS=29.5
# Preview sizes (App Store Connect's portrait app-preview sizes).
IPHONE_PREVIEW_SIZE=886x1920
IPAD_PREVIEW_SIZE=1200x1600

# --- Credentials ----------------------------------------------------------

# Sets SCREENSHOT_EUI, SCREENSHOT_API_ID and SCREENSHOT_API_KEY.
# Arguments: none. Returns 0; exits 1 if no credentials are found.
load_credentials() {
    if [[ -n "${SCREENSHOT_EUI:-}" && -n "${SCREENSHOT_API_ID:-}" && -n "${SCREENSHOT_API_KEY:-}" ]]; then
        return
    fi
    local config="$HOME/Library/Group Containers/439DFSB44F.org.davemercer.sensecapweather/widget-config.json"
    local ini="$REPO/apache/config/config.ini"
    if [[ ! -f "$config" && -f "$ini" ]]; then
        # The Apache endpoints' config has the same three values, under [sensecap].
        local read_ini='import configparser,sys; c=configparser.ConfigParser(); c.read(sys.argv[1]); print(c["sensecap"][sys.argv[2]])'
        SCREENSHOT_EUI=$(python3 -c "$read_ini" "$ini" device_eui)
        SCREENSHOT_API_ID=$(python3 -c "$read_ini" "$ini" api_id)
        SCREENSHOT_API_KEY=$(python3 -c "$read_ini" "$ini" api_key)
        return
    fi
    if [[ ! -f "$config" ]]; then
        echo "No credentials: set SCREENSHOT_EUI, SCREENSHOT_API_ID and SCREENSHOT_API_KEY," >&2
        echo "set up the Mac app so $config exists, or create $ini." >&2
        exit 1
    fi
    # Read without echoing: the values only ever live in this process's environment.
    SCREENSHOT_EUI=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["deviceEUI"])' "$config")
    SCREENSHOT_API_ID=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["apiID"])' "$config")
    SCREENSHOT_API_KEY=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["apiKey"])' "$config")
}

# --- Simulators -----------------------------------------------------------

# Creates the iPhone simulator ($IPHONE_SIM on $IOS_RUNTIME) if it's missing.
# Arguments: none. Returns non-zero if the simulator can't be created.
ensure_iphone_sim() {
    sim_udid "$IPHONE_SIM" "$IOS_RUNTIME" >/dev/null 2>&1 && return
    echo "Creating the $IPHONE_SIM simulator ($IOS_RUNTIME)..."
    xcrun simctl create "$IPHONE_SIM" "$IPHONE_DEVICE_TYPE" \
        "com.apple.CoreSimulator.SimRuntime.$(echo "$IOS_RUNTIME" | tr ' .' '--')" >/dev/null
}

# Prints the UDID of the simulator named $1 on runtime $2.
# Arguments: $1 = simulator name, $2 = runtime name.
# Exit status: 0 if found, 1 (with a message) if not.
sim_udid() {
    xcrun simctl list devices available -j | python3 -c '
import json, sys
name, runtime = sys.argv[1], sys.argv[2].replace(" ", "-").replace(".", "-")
for key, devices in json.load(sys.stdin)["devices"].items():
    if key.endswith(runtime):
        for d in devices:
            if d["name"] == name:
                print(d["udid"]); sys.exit(0)
sys.exit("No simulator named %r on %s" % (name, sys.argv[2]))
' "$1" "$2"
}

# Boots simulator $1 and gives it a clean status bar and Seattle as its location.
# Arguments: $1 = simulator UDID. Returns non-zero if booting fails.
prepare_sim() {
    local udid=$1
    xcrun simctl boot "$udid" 2>/dev/null || true
    xcrun simctl bootstatus "$udid" -b >/dev/null
    # Simulators copy the Mac's 24-hour clock setting; US screenshots want
    # 12-hour times in the status bar, which needs a restart to take effect.
    if [[ "$(xcrun simctl spawn "$udid" defaults read -g AppleICUForce24HourTime 2>/dev/null)" == "1" ]]; then
        xcrun simctl spawn "$udid" defaults write -g AppleICUForce24HourTime -bool false
        xcrun simctl shutdown "$udid"
        xcrun simctl boot "$udid"
        xcrun simctl bootstatus "$udid" -b >/dev/null
    fi
    xcrun simctl ui "$udid" appearance light 2>/dev/null || true  # not on watchOS
    set_status_bar "$udid"
    xcrun simctl location "$udid" set "$LATITUDE,$LONGITUDE" 2>/dev/null || true
}

# Gives simulator $1 a full-battery, full-signal status bar whose clock shows
# the current time, so it agrees with the dashboard's "As of" time.
# Arguments: $1 = simulator UDID. Returns 0; override failures are ignored.
set_status_bar() {
    local udid=$1 now
    now=$(date +%H:%M)  # 24-hour, so the simulator gets AM/PM right
    xcrun simctl status_bar "$udid" override --time "$now" --batteryState discharging --batteryLevel 100 \
        --wifiBars 3 --cellularMode active --cellularBars 4 --dataNetwork wifi 2>/dev/null \
        || xcrun simctl status_bar "$udid" override --time "$now" 2>/dev/null || true
}

# Launches bundle $2 on simulator $1 with ScreenshotMode's variables plus any
# extra NAME=value pairs in $3..., waits for it to load, and saves a
# screenshot to $OUT/$DEVICE_DIR/$SHOT_NAME.png.
# Arguments: $1 = UDID, $2 = bundle ID, $3 = shot name, $4... = NAME=value.
# Returns non-zero if the launch or screenshot fails.
shoot_sim() {
    local udid=$1 bundle=$2 name=$3; shift 3
    local env_args=(
        SIMCTL_CHILD_SCREENSHOT_EUI="$SCREENSHOT_EUI"
        SIMCTL_CHILD_SCREENSHOT_API_ID="$SCREENSHOT_API_ID"
        SIMCTL_CHILD_SCREENSHOT_API_KEY="$SCREENSHOT_API_KEY"
        SIMCTL_CHILD_SCREENSHOT_LATITUDE="$LATITUDE"
        SIMCTL_CHILD_SCREENSHOT_LONGITUDE="$LONGITUDE"
        SIMCTL_CHILD_SCREENSHOT_STATION_NAME="$STATION_NAME"
    )
    local extra
    for extra in "$@"; do env_args+=("SIMCTL_CHILD_$extra"); done
    xcrun simctl terminate "$udid" "$bundle" 2>/dev/null || true
    env "${env_args[@]}" xcrun simctl launch "$udid" "$bundle" "${LAUNCH_ARGS[@]}" >/dev/null
    sleep "$LOAD_WAIT"
    set_status_bar "$udid"
    mkdir -p "$OUT/$DEVICE_DIR"
    xcrun simctl io "$udid" screenshot --type=png "$OUT/$DEVICE_DIR/$name.png" >/dev/null 2>&1
    echo "  $DEVICE_DIR/$name.png ($(sips -g pixelWidth -g pixelHeight "$OUT/$DEVICE_DIR/$name.png" | awk '/pixel/ {printf "%s ", $2}'))"
}

# Builds the iOS app for the simulator and sets IOS_APP to it.
# Arguments: none. Returns 0; exits 1 if the build fails.
build_ios() {
    echo "Building the iOS app (Debug, simulator)..."
    xcodebuild -project "$REPO/ios/SenseCAP_Weather.xcodeproj" -scheme SenseCAP_Weather -configuration Debug \
        -destination 'generic/platform=iOS Simulator' -derivedDataPath "$DERIVED/ios" build \
        | grep -E 'error:|BUILD (SUCCEEDED|FAILED)' || true
    IOS_APP="$DERIVED/ios/Build/Products/Debug-iphonesimulator/SenseCAP_Weather.app"
    [[ -d "$IOS_APP" ]] || { echo "iOS build failed" >&2; exit 1; }
}

# Deletes device $1's earlier screenshots, captioned copies and preview.
# Arguments: $1 = device folder name. Returns 0 unless deletion fails.
clear_device() {
    rm -rf "${OUT:?}/$1" "$OUT/captioned/$1"
    rm -f "$PREVIEWS/$1.mp4"
}

# Installs the iOS app afresh on simulator $1 (so the setup guide shows again)
# and lets it use the simulator's location.
# Arguments: $1 = simulator UDID. Returns non-zero if installing fails.
fresh_install() {
    local udid=$1
    xcrun simctl terminate "$udid" "$IOS_BUNDLE_ID" 2>/dev/null || true
    xcrun simctl uninstall "$udid" "$IOS_BUNDLE_ID" 2>/dev/null || true
    xcrun simctl install "$udid" "$IOS_APP"
    xcrun simctl privacy "$udid" grant location "$IOS_BUNDLE_ID" 2>/dev/null || true
}

# The five iPhone/iPad shots (dashboard, station cards, a history chart, and
# the station and local forecasts), then the preview video, of simulator $1
# into folder $2, with the preview cut to size $3 (WIDTHxHEIGHT).
# Arguments: $1 = simulator name, $2 = device folder, $3 = preview size.
# Returns non-zero if a step fails.
shoot_ios_device() {
    local sim=$1 size=$3
    DEVICE_DIR=$2
    local udid
    udid=$(sim_udid "$sim" "$IOS_RUNTIME")
    echo "$sim ($udid):"
    clear_device "$DEVICE_DIR"
    prepare_sim "$udid"
    fresh_install "$udid"
    shoot_sim "$udid" "$IOS_BUNDLE_ID" 1-dashboard
    shoot_sim "$udid" "$IOS_BUNDLE_ID" 2-station-cards SCREENSHOT_SCROLL=cards
    shoot_sim "$udid" "$IOS_BUNDLE_ID" 3-temperature-chart SCREENSHOT_CHART=4097
    shoot_sim "$udid" "$IOS_BUNDLE_ID" 4-forecast SCREENSHOT_PAGE=1
    shoot_sim "$udid" "$IOS_BUNDLE_ID" 5-local-forecast SCREENSHOT_PAGE=2
    record_preview "$udid" "$DEVICE_DIR" "$size"
}

# Records ScreenshotMode's tour on simulator $1 and cuts it into
# $PREVIEWS/$2.mp4 at size $3 (WIDTHxHEIGHT): from just after launch, at most
# $PREVIEW_MAX_SECONDS long, H.264 at 30 fps with a silent stereo AAC track.
# Arguments: $1 = simulator UDID, $2 = device folder, $3 = size.
# Returns non-zero if recording or encoding fails.
record_preview() {
    local udid=$1 name=$2 size=$3
    local raw="$PREVIEW_RAW/$name.mov" out="$PREVIEWS/$name.mp4"
    local recorder_log="$PREVIEW_RAW/$name.log" i
    mkdir -p "$PREVIEW_RAW" "$PREVIEWS"
    fresh_install "$udid"
    set_status_bar "$udid"
    xcrun simctl io "$udid" recordVideo --codec=h264 --force "$raw" >"$recorder_log" 2>&1 &
    local recorder=$!
    # Launch as soon as the recorder says it has started (within 20 s), so
    # the launch is at the start of the recording.
    for i in {1..80}; do
        grep -q "Recording started" "$recorder_log" && break
        sleep 0.25
    done
    env SIMCTL_CHILD_SCREENSHOT_EUI="$SCREENSHOT_EUI" SIMCTL_CHILD_SCREENSHOT_API_ID="$SCREENSHOT_API_ID" \
        SIMCTL_CHILD_SCREENSHOT_API_KEY="$SCREENSHOT_API_KEY" SIMCTL_CHILD_SCREENSHOT_LATITUDE="$LATITUDE" \
        SIMCTL_CHILD_SCREENSHOT_LONGITUDE="$LONGITUDE" SIMCTL_CHILD_SCREENSHOT_STATION_NAME="$STATION_NAME" \
        SIMCTL_CHILD_SCREENSHOT_DEMO=1 \
        xcrun simctl launch "$udid" "$IOS_BUNDLE_ID" "${LAUNCH_ARGS[@]}" >/dev/null
    sleep "$PREVIEW_RECORD_SECONDS"
    kill -INT "$recorder"
    wait "$recorder" 2>/dev/null || true
    xcrun simctl terminate "$udid" "$IOS_BUNDLE_ID" 2>/dev/null || true
    # The recording starts at the launch; skip its animation. It ran
    # $PREVIEW_RECORD_SECONDS, but the recorder writes no frames while the
    # screen is still, so a still ending is restored by repeating the last
    # frame (tpad).
    local start=$PREVIEW_LEAD_IN length
    length=$(python3 -c 'import sys; r, s, m = map(float, sys.argv[1:]); print(round(min(m, r - s), 2))' \
        "$PREVIEW_RECORD_SECONDS" "$start" "$PREVIEW_MAX_SECONDS")
    ffmpeg -y -loglevel error -ss "$start" -i "$raw" \
        -f lavfi -i anullsrc=channel_layout=stereo:sample_rate=44100 -t "$length" \
        -vf "tpad=stop_mode=clone:stop_duration=10,scale=${size%x*}:${size#*x}:flags=lanczos,fps=30,format=yuv420p" \
        -c:v libx264 -profile:v high -level 4.0 -b:v 10M -maxrate 12M -bufsize 20M \
        -c:a aac -b:a 256k -ar 44100 -movflags +faststart "$out"
    echo "  app-previews/$name.mp4 ($size, ${length}s)"
}

# The three watch shots: the top of the dashboard, the Derived row, and Sun &
# Moon. The watch app needs no paired iPhone here: ScreenshotMode hands it
# credentials directly.
# Arguments: none. Returns 0; exits 1 if the build fails.
shoot_watch() {
    echo "Building the watch app (Debug, simulator)..."
    xcodebuild -project "$REPO/ios/SenseCAP_Weather.xcodeproj" -scheme "SenseCAP_Weather Watch App" \
        -configuration Debug -destination 'generic/platform=watchOS Simulator' \
        -derivedDataPath "$DERIVED/watch" build | grep -E 'error:|BUILD (SUCCEEDED|FAILED)' || true
    local app="$DERIVED/watch/Build/Products/Debug-watchsimulator/SenseCAP_Weather.app"
    [[ -d "$app" ]] || { echo "watch build failed" >&2; exit 1; }
    DEVICE_DIR=watch-44mm
    clear_device "$DEVICE_DIR"
    local udid
    udid=$(sim_udid "$WATCH_SIM" "$WATCH_RUNTIME")
    echo "$WATCH_SIM ($udid):"
    prepare_sim "$udid"
    xcrun simctl uninstall "$udid" "$WATCH_BUNDLE_ID" 2>/dev/null || true
    xcrun simctl install "$udid" "$app"
    shoot_sim "$udid" "$WATCH_BUNDLE_ID" 1-dashboard
    shoot_sim "$udid" "$WATCH_BUNDLE_ID" 2-derived SCREENSHOT_SCROLL=derived
    shoot_sim "$udid" "$WATCH_BUNDLE_ID" 3-sun-moon SCREENSHOT_SCROLL=sunMoon
    xcrun simctl terminate "$udid" "$WATCH_BUNDLE_ID" 2>/dev/null || true
}

# The four Mac shots: dashboard, station cards, a history chart, and the
# station forecast. The Debug app is launched directly (so it gets the
# environment), its window captured, and centred on a 2880x1800 background,
# one of the Mac App Store's accepted sizes.
# Arguments: none. Returns 0; exits 1 if the build or a capture fails.
shoot_mac() {
    echo "Building the Mac app (Debug)..."
    # The app's keychain group needs a provisioning profile, which automatic
    # signing fetches or creates.
    xcodebuild -project "$REPO/macos/SenseCAP_Weather.xcodeproj" -scheme SenseCAP_Weather -configuration Debug \
        -derivedDataPath "$DERIVED/mac" -allowProvisioningUpdates build | grep -E 'error:|BUILD (SUCCEEDED|FAILED)' || true
    local binary="$DERIVED/mac/Build/Products/Debug/SenseCAP Weather.app/Contents/MacOS/SenseCAP Weather"
    [[ -x "$binary" ]] || { echo "Mac build failed" >&2; exit 1; }
    DEVICE_DIR=mac
    clear_device "$DEVICE_DIR"
    rm -rf "$MAC_WINDOWS"
    mkdir -p "$OUT/$DEVICE_DIR"
    echo "Mac:"
    # The installed app shares the Debug build's bundle ID; quit it so only one runs.
    osascript -e 'quit app id "org.davemercer.sensecapweather"' 2>/dev/null || true
    # quit returns before the app has gone; wait (up to 10 s) until it has.
    local i
    for i in {1..20}; do
        pgrep -f "SenseCAP Weather.app/Contents/MacOS" >/dev/null || break
        sleep 0.5
    done
    shoot_mac_one "$binary" 1-dashboard
    shoot_mac_one "$binary" 2-station-cards SCREENSHOT_SCROLL=cards
    shoot_mac_one "$binary" 3-temperature-chart SCREENSHOT_CHART=4097
    shoot_mac_one "$binary" 4-forecast SCREENSHOT_PAGE=1
}

# Launches the Mac app binary $1 with ScreenshotMode's variables plus any
# extra NAME=value pairs in $3..., captures its window, and saves it centred
# on a 2880x1800 background as $OUT/mac/$2.png. A launch whose window never
# reaches the screen is retried, up to three launches in all.
# Arguments: $1 = app binary, $2 = shot name, $3... = NAME=value.
# Returns 0; exits 1 after three failed launches.
shoot_mac_one() {
    local attempt
    for attempt in 1 2 3; do
        mac_attempt "$@" && return 0
        echo "  (window not captured; relaunching)" >&2
    done
    echo "Couldn't capture the Mac app's window for $2" >&2
    exit 1
}

# One launch-and-capture for shoot_mac_one; returns non-zero if the window
# couldn't be captured.
# Arguments: $1 = app binary, $2 = shot name, $3... = NAME=value.
# Returns 0 on success, 1 if no window was captured.
mac_attempt() {
    local binary=$1 name=$2; shift 2
    # The bare window capture is kept in $MAC_WINDOWS, for caption.py.
    local raw="$MAC_WINDOWS/$name.png"
    mkdir -p "$MAC_WINDOWS"
    env SCREENSHOT_EUI="$SCREENSHOT_EUI" SCREENSHOT_API_ID="$SCREENSHOT_API_ID" \
        SCREENSHOT_API_KEY="$SCREENSHOT_API_KEY" SCREENSHOT_LATITUDE="$LATITUDE" \
        SCREENSHOT_LONGITUDE="$LONGITUDE" SCREENSHOT_STATION_NAME="$STATION_NAME" \
        SCREENSHOT_WINDOW_SIZE="$MAC_WINDOW_SIZE" "$@" \
        "$binary" "${LAUNCH_ARGS[@]}" >/dev/null 2>&1 &
    local pid=$!
    sleep "$LOAD_WAIT"
    # The window can take a moment longer to come on screen, or be replaced
    # while resizing, so look it up and capture it together, retrying for 10 s.
    local window i
    rm -f "$raw"
    for i in {1..10}; do
        window=$(swift "$REPO/scripts/app_store_screenshots/window_id.swift" "$pid" 2>/dev/null) \
            && screencapture -x -o -l "$window" "$raw" 2>/dev/null && [[ -s "$raw" ]] && break
        sleep 1
    done
    if [[ ! -s "$raw" ]]; then
        kill "$pid" 2>/dev/null || true
        wait "$pid" 2>/dev/null || true
        return 1
    fi
    kill "$pid" 2>/dev/null || true
    wait "$pid" 2>/dev/null || true
    python3 "$REPO/scripts/app_store_screenshots/mac_canvas.py" "$raw" "$OUT/$DEVICE_DIR/$name.png"
    echo "  $DEVICE_DIR/$name.png ($(sips -g pixelWidth -g pixelHeight "$OUT/$DEVICE_DIR/$name.png" | awk '/pixel/ {printf "%s ", $2}'))"
}

# --- Main -----------------------------------------------------------------

# Devices to shoot: iphone, ipad, watch and/or mac.
TARGETS=("$@")
[[ ${#TARGETS[@]} -gt 0 ]] || TARGETS=(iphone ipad watch mac)
load_credentials

for target in "${TARGETS[@]}"; do
    case "$target" in
        iphone) [[ -n "${IOS_APP:-}" ]] || build_ios; ensure_iphone_sim
                shoot_ios_device "$IPHONE_SIM" iphone-6.3 "$IPHONE_PREVIEW_SIZE" ;;
        ipad)   [[ -n "${IOS_APP:-}" ]] || build_ios; shoot_ios_device "$IPAD_SIM" ipad-13 "$IPAD_PREVIEW_SIZE" ;;
        watch)  shoot_watch ;;
        mac)    shoot_mac ;;
        *) echo "Unknown target: $target (use iphone, ipad, watch or mac)" >&2; exit 1 ;;
    esac
done
echo "Adding captions (English):"
python3 "$REPO/scripts/app_store_screenshots/caption.py" "$OUT" "$MAC_WINDOWS"
echo "Screenshots are in $OUT (plain) and $OUT/captioned; previews in $PREVIEWS"
