#!/usr/bin/env bash
# daemons/publishers/cwop/installer/install.sh
#
# Purpose:
#   Installs the CWOP publisher as a systemd service on Ubuntu/Debian,
#   rolling back on failure.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# install.sh — install the SenseCAP CWOP Publisher daemon on Ubuntu 26
# Server (or any systemd-based Debian/Ubuntu host).
#
# What it does:
#   1. Installs python3 (stdlib only — no pip packages needed, matching
#      the rest of this repo).
#   2. Syntax-checks daemons/include/src and daemons/publishers/cwop/src.
#   3. Creates an unprivileged system account (default: "sensecap" — the
#      same default the SenseCAP Poller and WU Publisher installers use,
#      since every daemon in this repo is designed to share one host-wide
#      account; see "Sharing a host with other daemons" below) that the
#      daemon runs as.
#   4. Deploys a clean copy of the whole daemons/ tree to an install
#      directory (default /opt/sensecap-weather) — not just this
#      daemon's own subtree, same reasoning as every other installer in
#      this repo: this daemon's own sys.path setup expects daemons/include
#      to sit alongside it at a fixed relative location.
#   5. Creates /etc/sensecap-weather/cwop_publisher.ini from the example
#      template, prompting for the CWOP station ID/passcode/latitude/
#      longitude/check interval, then locks the file down to be readable
#      only by the service account.
#   6. Creates /var/log/sensecap-weather, owned by the service account
#      (reused as-is if the poller or WU publisher has already created
#      it).
#   7. Installs a systemd unit (sensecap-cwop-publisher.service), enables
#      it, and starts it.
#
# Re-running is safe — it re-syncs code changes without touching an
# already-configured cwop_publisher.ini, and without touching any of this
# daemon's own runtime state under /var/tmp either (the last-published
# marker, and the rain-since-midnight/trailing-24-hour totals
# rain_tracker.py persists) — only uninstall.sh deletes those, so a
# reinstall/upgrade mid-day doesn't lose credit for rain that already fell.
#
# If any step fails, everything this run created is undone (daemons/
# REQUIREMENTS.md: "A failed install will undo any changes made up to the
# failure") — see rollback() below. When upgrading, that means the
# previous code, config, permissions and service are all put back as they
# were, and the service is restarted on the previous code.
#
# Sharing a host with other daemons: /opt/sensecap-weather,
# /etc/sensecap-weather, and /var/log/sensecap-weather are host-wide,
# shared by every SenseCAP Weather daemon (daemons/README.md) — installing
# this daemon after the poller and/or the WU publisher reuses what their
# installers already created (service account, install dir, config dir,
# log dir) rather than creating a second, conflicting copy. Uninstalling
# is the corresponding concern uninstall.sh has to get right — see its own
# header comment.
#
# Usage (from a clone of this repo):
#   sudo bash daemons/publishers/cwop/installer/install.sh
#
# Options:
#   --install-dir DIR       Where to deploy the app (default: /opt/sensecap-weather)
#   --source-dir DIR        Local repo checkout to deploy from (default:
#                            auto-detected from this script's own location)
#   --repo-url URL          Instead of --source-dir, git clone this URL to
#                            use as the source (requires network/auth access)
#   --branch NAME            Branch to clone with --repo-url (default: main)
#   --service-user NAME       System account to run the daemon as (default: sensecap)
#   --station-id ID              CWOP station ID / APRS callsign — skips its prompt
#   --passcode CODE                  APRS-IS login passcode (default -1) — skips its prompt
#   --latitude DEGREES                   Station latitude, decimal degrees — skips its prompt
#   --longitude DEGREES                      Station longitude, decimal degrees — skips its prompt
#   --check-interval SECONDS                     Check interval in seconds (min 10) —
#                                                  skips its prompt
#   --non-interactive                              Never prompt; leave any value not given
#                                                    via the flags above as a placeholder. A new
#                                                    install needs --latitude and --longitude
#   -h, --help                                       Show this help
set -euo pipefail

# ---------------------------------------------------------------------------
# Defaults / argument parsing
# ---------------------------------------------------------------------------
# Deployment directory (absolute path); set by --install-dir.
INSTALL_DIR="/opt/sensecap-weather"
# Repo checkout to deploy from; empty until given or auto-detected.
SOURCE_DIR=""
# Git URL to clone as the source; empty means use a local checkout.
REPO_URL=""
# Branch cloned with --repo-url.
BRANCH="main"
# System account the daemon runs as.
SERVICE_USER="sensecap"
# 1 to never prompt, 0 otherwise.
NON_INTERACTIVE=0
# Station ID from flag or prompt; empty leaves the placeholder.
STATION_ID=""
# APRS-IS passcode from flag or prompt; defaults to -1.
PASSCODE=""
# Station latitude, decimal degrees, -90 to 90; empty until given.
LATITUDE=""
# Station longitude, decimal degrees, -180 to 180; empty until given.
LONGITUDE=""
# Seconds between data-file checks, integer >= 10; empty until given.
CHECK_INTERVAL=""

# Smallest accepted check interval, seconds (matches config.py).
MIN_CHECK_INTERVAL_SECONDS=10

# Prints this script's header comment as help text.
# Takes no arguments; returns the exit status of awk.
usage() { awk '/^#!/{next} /^set -euo pipefail/{exit} {sub(/^# ?/,""); print}' "$0"; }

while [[ $# -gt 0 ]]; do
    case "$1" in
        --install-dir) INSTALL_DIR="$2"; shift 2 ;;
        --source-dir) SOURCE_DIR="$2"; shift 2 ;;
        --repo-url) REPO_URL="$2"; shift 2 ;;
        --branch) BRANCH="$2"; shift 2 ;;
        --service-user) SERVICE_USER="$2"; shift 2 ;;
        --station-id) STATION_ID="$2"; shift 2 ;;
        --passcode) PASSCODE="$2"; shift 2 ;;
        --latitude) LATITUDE="$2"; shift 2 ;;
        --longitude) LONGITUDE="$2"; shift 2 ;;
        --check-interval) CHECK_INTERVAL="$2"; shift 2 ;;
        --non-interactive) NON_INTERACTIVE=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) echo "Unknown option: $1" >&2; usage; exit 1 ;;
    esac
done

# Prints a progress message to stdout.
# $@ - message words. Returns the exit status of echo (0 normally).
log()  { echo -e "\033[1;32m==>\033[0m $*"; }
# Prints a warning to stderr.
# $@ - message words. Returns the exit status of echo (0 normally).
warn() { echo -e "\033[1;33m==> WARNING:\033[0m $*" >&2; }
# Prints an error to stderr and ends the script.
# $@ - message words. Does not return; exits with status 1.
die()  { echo -e "\033[1;31m==> ERROR:\033[0m $*" >&2; exit 1; }

# ---------------------------------------------------------------------------
# Rollback bookkeeping — daemons/REQUIREMENTS.md: "A failed install will
# undo any changes made up to the failure." Each step below flips one of
# these flags only once it has actually made a change, so rollback() only
# undoes what this run really did — in particular, if the poller (or any
# other SenseCAP daemon) already created the shared service account/
# install dir/config dir/log dir, the corresponding *_PREEXISTED flag below
# ends up 1 and rollback leaves that shared resource alone.
# ---------------------------------------------------------------------------
# 1 once this run has created the service account, else 0.
CREATED_SERVICE_USER=0
# 1 if the install directory existed before this run, else 0.
INSTALL_DIR_PREEXISTED=0
# 1 if the config directory existed before this run, else 0.
CONFIG_DIR_PREEXISTED=0
# 1 if the log directory existed before this run, else 0.
LOG_DIR_PREEXISTED=0
# 1 once this run has started writing the unit file, else 0.
INSTALLED_SERVICE_UNIT=0
# 1 once this run has enabled the service, else 0.
ENABLED_SERVICE=0
# 1 if this daemon's unit file existed before this run (an upgrade), else 0.
SERVICE_UNIT_PREEXISTED=0
# Contents of that earlier unit file; empty on a fresh install.
PREVIOUS_SERVICE_UNIT=""
# 1 if the service was enabled before this run, else 0.
SERVICE_WAS_ENABLED=0
# 1 if the service was running, or waiting for systemd to restart it, before
# this run, else 0.
SERVICE_WAS_RUNNING=0
# 1 if this daemon's config file existed before this run, else 0.
CONFIG_FILE_PREEXISTED=0
# Owner, permissions and path of the existing config folder, config file and
# log folder, one "uid:gid mode path" line each; empty on a clean host.
PREVIOUS_ATTRIBUTES=""
# Private folder beside INSTALL_DIR holding a copy of the previous code while
# this run replaces it; empty when there is none.
BACKUP_DIR=""
# 1 once this run may have changed the code, config or log folders, else 0.
DEPLOY_STARTED=0
# Temporary folder holding the --repo-url clone; empty when not cloning.
CLONE_DIR=""
# 1 once the install has completed, which disables rollback.
INSTALL_SUCCEEDED=0

# This daemon's systemd unit file.
SERVICE_UNIT_PATH="/etc/systemd/system/sensecap-cwop-publisher.service"
# Config directory shared by all SenseCAP daemons.
CONFIG_DIR="/etc/sensecap-weather"
# This daemon's .ini file.
CONFIG_FILE="$CONFIG_DIR/cwop_publisher.ini"
# Log directory shared by all SenseCAP daemons.
LOG_DIR_PATH="/var/log/sensecap-weather"

# EXIT trap: undoes this run's changes unless the install succeeded.
# Takes no arguments; returns 0. The script keeps its original exit status.
rollback() {
    [[ "$INSTALL_SUCCEEDED" -eq 1 ]] && return
    warn "Install failed — undoing changes made so far ..."

    # A second Ctrl-C mustn't leave the host half reverted.
    trap '' INT TERM HUP
    # 1 until something can't be put back.
    local reverted=1 owner mode path

    # Stop the new version before changing the files under it. Until
    # ENABLED_SERVICE is set the old process hasn't been touched.
    if [[ "$ENABLED_SERVICE" -eq 1 ]]; then
        systemctl stop sensecap-cwop-publisher >/dev/null 2>&1 || true
        if [[ "$SERVICE_UNIT_PREEXISTED" -eq 0 ]]; then
            systemctl disable sensecap-cwop-publisher >/dev/null 2>&1 || true
        fi
    fi

    if [[ "$LOG_DIR_PREEXISTED" -eq 0 ]]; then
        rm -rf "$LOG_DIR_PATH"
    fi
    if [[ "$CONFIG_DIR_PREEXISTED" -eq 0 ]]; then
        rm -rf "$CONFIG_DIR"
    fi
    if [[ "$INSTALL_DIR_PREEXISTED" -eq 0 ]]; then
        rm -rf "$INSTALL_DIR"
    fi
    if [[ "$DEPLOY_STARTED" -eq 1 ]]; then
        if [[ -n "$BACKUP_DIR" ]]; then
            # Emptied first, so that no file of the new version stays behind.
            if ! find "$INSTALL_DIR/" -mindepth 1 -delete ||
                ! cp -a "$BACKUP_DIR/code/." "$INSTALL_DIR/"; then
                reverted=0
                warn "Couldn't restore $INSTALL_DIR. The previous code is in $BACKUP_DIR/code."
                BACKUP_DIR=""
            fi
        fi
        if [[ "$CONFIG_FILE_PREEXISTED" -eq 0 ]]; then
            rm -f "$CONFIG_FILE" || reverted=0
        fi
        while read -r owner mode path; do
            [[ -n "$path" ]] || continue
            chown "$owner" "$path" || reverted=0
            chmod "$mode" "$path" || reverted=0
        done <<< "$PREVIOUS_ATTRIBUTES"
    fi

    if [[ "$INSTALLED_SERVICE_UNIT" -eq 1 ]]; then
        if [[ "$SERVICE_UNIT_PREEXISTED" -eq 1 ]]; then
            if ! printf '%s\n' "$PREVIOUS_SERVICE_UNIT" > "$SERVICE_UNIT_PATH"; then
                reverted=0
                warn "Couldn't restore $SERVICE_UNIT_PATH."
            fi
        else
            rm -f "$SERVICE_UNIT_PATH"
        fi
        systemctl daemon-reload >/dev/null 2>&1 || true
        if [[ "$SERVICE_WAS_ENABLED" -eq 1 ]]; then
            systemctl enable sensecap-cwop-publisher >/dev/null 2>&1 || reverted=0
        elif [[ "$SERVICE_UNIT_PREEXISTED" -eq 1 ]]; then
            systemctl disable sensecap-cwop-publisher >/dev/null 2>&1 || true
        fi
    fi
    if [[ "$ENABLED_SERVICE" -eq 1 && "$SERVICE_WAS_RUNNING" -eq 1 ]]; then
        if ! systemctl restart sensecap-cwop-publisher >/dev/null 2>&1; then
            reverted=0
            warn "Couldn't restart sensecap-cwop-publisher — check: systemctl status sensecap-cwop-publisher"
        fi
    fi

    if [[ "$CREATED_SERVICE_USER" -eq 1 ]]; then
        userdel "$SERVICE_USER" >/dev/null 2>&1 || true
    fi
    if [[ -n "$BACKUP_DIR" ]]; then
        rm -rf "$BACKUP_DIR"
    fi
    if [[ -n "$CLONE_DIR" ]]; then
        rm -rf "$CLONE_DIR"
    fi
    if [[ "$reverted" -eq 1 ]]; then
        warn "Rollback complete — the host should be back to its pre-install state."
    else
        warn "Rollback finished, but not everything could be put back — see the messages above."
    fi
}
# Note which shared folders are already there before the trap can fire:
# rollback() removes any folder not marked here, and an early failure must
# not take other daemons' files with it.
[[ -d "$INSTALL_DIR" ]] && INSTALL_DIR_PREEXISTED=1
[[ -d "$CONFIG_DIR" ]] && CONFIG_DIR_PREEXISTED=1
[[ -d "$LOG_DIR_PATH" ]] && LOG_DIR_PREEXISTED=1
# Likewise note who owns what the install steps below re-own, and this daemon's
# own config file.
[[ -e "$CONFIG_FILE" ]] && CONFIG_FILE_PREEXISTED=1
for existing in "$CONFIG_DIR" "$CONFIG_FILE" "$LOG_DIR_PATH"; do
    if [[ -e "$existing" ]]; then
        PREVIOUS_ATTRIBUTES+="$(stat -L -c '%u:%g %a' "$existing") $existing"$'\n'
    fi
done
# And this daemon's own service, so a failed upgrade can restore it.
if [[ -e "$SERVICE_UNIT_PATH" ]]; then
    SERVICE_UNIT_PREEXISTED=1
    PREVIOUS_SERVICE_UNIT="$(cat "$SERVICE_UNIT_PATH")"
    if systemctl is-enabled --quiet sensecap-cwop-publisher 2>/dev/null; then
        SERVICE_WAS_ENABLED=1
    fi
    case "$(systemctl is-active sensecap-cwop-publisher 2>/dev/null || true)" in
        active|activating|reloading) SERVICE_WAS_RUNNING=1 ;;
    esac
fi
trap rollback EXIT

# ---------------------------------------------------------------------------
# Sanity checks
# ---------------------------------------------------------------------------
if [[ $EUID -ne 0 ]]; then
    die "Must be run as root (try: sudo bash $0 ...)"
fi

if ! command -v apt-get >/dev/null 2>&1; then
    die "This script targets Debian/Ubuntu (needs apt-get)."
fi

if ! command -v systemctl >/dev/null 2>&1; then
    die "This script requires systemd (needs systemctl)."
fi

if [[ -r /etc/os-release ]]; then
    . /etc/os-release
    if [[ "${ID:-}" != "ubuntu" && "${ID_LIKE:-}" != *debian* ]]; then
        warn "This doesn't look like Ubuntu/Debian (\$ID=${ID:-unknown}) — continuing anyway."
    fi
fi

if [[ -n "$CHECK_INTERVAL" && "$CHECK_INTERVAL" -lt "$MIN_CHECK_INTERVAL_SECONDS" ]]; then
    die "--check-interval must be at least $MIN_CHECK_INTERVAL_SECONDS seconds."
fi

# Without a position, the station would be published at 0N 0E.
if [[ ! -f "$CONFIG_FILE" && ( -z "$LATITUDE" || -z "$LONGITUDE" ) ]] &&
    [[ "$NON_INTERACTIVE" -eq 1 || ! -t 0 ]]; then
    die "Can't ask for the station's position here: pass both --latitude and --longitude."
fi

# ---------------------------------------------------------------------------
# Resolve the source tree to deploy from
# ---------------------------------------------------------------------------
if [[ -n "$REPO_URL" ]]; then
    [[ -n "$SOURCE_DIR" ]] && die "Use either --repo-url or --source-dir, not both."
    command -v git >/dev/null 2>&1 || { apt-get update -qq && apt-get install -y -qq git; }
    CLONE_DIR="$(mktemp -d)"
    log "Cloning $REPO_URL (branch $BRANCH) into $CLONE_DIR ..."
    git clone --depth 1 --branch "$BRANCH" "$REPO_URL" "$CLONE_DIR"
    SOURCE_DIR="$CLONE_DIR"
elif [[ -z "$SOURCE_DIR" ]]; then
    # Auto-detect: this script lives at
    # <repo>/daemons/publishers/cwop/installer/install.sh
    # Absolute path of the directory holding this script.
    SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
    SOURCE_DIR="$(cd "$SCRIPT_DIR/../../../.." && pwd)"
fi

[[ -f "$SOURCE_DIR/daemons/publishers/cwop/src/publisher.py" ]] || \
    die "Couldn't find daemons/publishers/cwop/src/publisher.py under '$SOURCE_DIR' — pass --source-dir or --repo-url."

log "Deploying from: $SOURCE_DIR"
log "Deploying to:   $INSTALL_DIR"

# ---------------------------------------------------------------------------
# Install packages
# ---------------------------------------------------------------------------
log "Installing python3 + rsync ..."
apt-get update -qq
apt-get install -y -qq python3 rsync

# ---------------------------------------------------------------------------
# Syntax-check before doing anything else
# ---------------------------------------------------------------------------
log "Syntax-checking daemon code ..."
python3 -m py_compile \
    "$SOURCE_DIR"/daemons/include/src/*.py \
    "$SOURCE_DIR"/daemons/publishers/cwop/src/*.py

# ---------------------------------------------------------------------------
# Service account
# ---------------------------------------------------------------------------
if id -u "$SERVICE_USER" >/dev/null 2>&1; then
    log "Service account '$SERVICE_USER' already exists — reusing it."
else
    log "Creating unprivileged system account '$SERVICE_USER' ..."
    useradd --system --no-create-home --shell /usr/sbin/nologin "$SERVICE_USER"
    CREATED_SERVICE_USER=1
fi

# ---------------------------------------------------------------------------
# Deploy code
#
# The whole daemons/ tree is synced (not just daemons/publishers/cwop and
# daemons/include) — same reasoning as every other installer in this
# repo: it's harmless (and, if the poller or WU publisher is also
# installed here, brings them up to date too) since it's always the same
# source tree any of these installers would sync.
# ---------------------------------------------------------------------------
if [[ "$INSTALL_DIR_PREEXISTED" -eq 1 ]]; then
    log "Backing up the current code in case this upgrade fails ..."
    BACKUP_DIR="$(mktemp -d "${INSTALL_DIR%/}.rollback.XXXXXX")"
    cp -a "$INSTALL_DIR/." "$BACKUP_DIR/code"
fi
# Only set once the backup is complete: rollback() must not restore half of one.
DEPLOY_STARTED=1
mkdir -p "$INSTALL_DIR"
log "Syncing daemons/ tree ..."
rsync -a --delete "$SOURCE_DIR/daemons/" "$INSTALL_DIR/daemons/"

chown -R root:root "$INSTALL_DIR"
find "$INSTALL_DIR" -type d -exec chmod 755 {} +
find "$INSTALL_DIR" -type f -exec chmod 644 {} +
chmod 755 \
    "$INSTALL_DIR"/daemons/publishers/cwop/src/*.py \
    "$INSTALL_DIR"/daemons/publishers/cwop/scripts/*.sh

# ---------------------------------------------------------------------------
# Config file — create from template, then prompt for (or take from flags)
# the CWOP station details and check interval, and write them in.
# ---------------------------------------------------------------------------

if [[ ! -f "$CONFIG_FILE" ]]; then
    log "Creating $CONFIG_FILE from template ..."
    mkdir -p "$CONFIG_DIR"
    cp "$INSTALL_DIR/daemons/publishers/cwop/installer/config.ini.example" "$CONFIG_FILE"

    if [[ "$NON_INTERACTIVE" -eq 0 && -t 0 ]]; then
        echo
        echo "Enter your CWOP station details. If you don't have a station ID yet,"
        echo "register one for free at https://www.wxqa.com/ (see cwop/README.md's"
        echo "'Station ID and passcode')."
        [[ -z "$STATION_ID" ]] && read -rp "  Station ID (e.g. CW1234): " STATION_ID
        if [[ -z "$PASSCODE" ]]; then
            read -rp "  Passcode (leave blank for -1, the default for non-ham station IDs): " PASSCODE
            [[ -z "$PASSCODE" ]] && PASSCODE="-1"
        fi
        if [[ -z "$LATITUDE" ]]; then
            while true; do
                read -rp "  Station latitude, decimal degrees (e.g. 49.0583, south is negative): " LATITUDE
                python3 -c "v=float('$LATITUDE'); exit(0 if -90<=v<=90 else 1)" 2>/dev/null && break
                echo "    Must be a decimal number between -90 and 90."
                LATITUDE=""
            done
        fi
        if [[ -z "$LONGITUDE" ]]; then
            while true; do
                read -rp "  Station longitude, decimal degrees (e.g. -72.0292, west is negative): " LONGITUDE
                python3 -c "v=float('$LONGITUDE'); exit(0 if -180<=v<=180 else 1)" 2>/dev/null && break
                echo "    Must be a decimal number between -180 and 180."
                LONGITUDE=""
            done
        fi
        if [[ -z "$CHECK_INTERVAL" ]]; then
            while true; do
                read -rp "  Check interval in seconds (minimum $MIN_CHECK_INTERVAL_SECONDS, default 60): " CHECK_INTERVAL
                [[ -z "$CHECK_INTERVAL" ]] && CHECK_INTERVAL="60" && break
                if [[ "$CHECK_INTERVAL" =~ ^[0-9]+$ ]] && [[ "$CHECK_INTERVAL" -ge "$MIN_CHECK_INTERVAL_SECONDS" ]]; then
                    break
                fi
                echo "    Must be a whole number >= $MIN_CHECK_INTERVAL_SECONDS."
                CHECK_INTERVAL=""
            done
        fi
    fi
    [[ -z "$PASSCODE" ]] && PASSCODE="-1"
    [[ -z "$CHECK_INTERVAL" ]] && CHECK_INTERVAL="60"
    if [[ "$CHECK_INTERVAL" -lt "$MIN_CHECK_INTERVAL_SECONDS" ]]; then
        warn "Check interval $CHECK_INTERVAL is below the minimum — using $MIN_CHECK_INTERVAL_SECONDS instead."
        CHECK_INTERVAL="$MIN_CHECK_INTERVAL_SECONDS"
    fi

    # Substitute the collected values for the template placeholders, passing
    # them to the inline Python through the environment, not its source.
    log "Writing station details into $(basename "$CONFIG_FILE") ..."
    CWOP_STATION_ID="$STATION_ID" CWOP_PASSCODE="$PASSCODE" \
        CWOP_LATITUDE="$LATITUDE" CWOP_LONGITUDE="$LONGITUDE" \
        CWOP_CHECK_INTERVAL="$CHECK_INTERVAL" \
        python3 - "$CONFIG_FILE" <<'PYEOF'
import os
import sys

path = sys.argv[1]
with open(path) as f:
    content = f.read()

replacements = {
    "station_id = YOUR_STATION_ID": f"station_id = {os.environ.get('CWOP_STATION_ID', '')}",
    "passcode = -1": f"passcode = {os.environ.get('CWOP_PASSCODE', '-1')}",
    "latitude = 0.0": f"latitude = {os.environ.get('CWOP_LATITUDE', '0.0')}",
    "longitude = 0.0": f"longitude = {os.environ.get('CWOP_LONGITUDE', '0.0')}",
    "check_interval_seconds = 60": f"check_interval_seconds = {os.environ.get('CWOP_CHECK_INTERVAL', '60')}",
}
for placeholder, value in replacements.items():
    content = content.replace(placeholder, value)

with open(path, "w") as f:
    f.write(content)
PYEOF

    if [[ -z "$STATION_ID" ]]; then
        warn "Station ID was left blank — edit $CONFIG_FILE to fill it in, then run: systemctl restart sensecap-cwop-publisher"
    fi
else
    log "$CONFIG_FILE already exists — leaving it untouched."
    if [[ -n "$STATION_ID$PASSCODE$LATITUDE$LONGITUDE$CHECK_INTERVAL" ]]; then
        warn "Ignoring station-detail/interval flags: $CONFIG_FILE already exists." \
             "Edit it directly, or delete it and re-run this script to be prompted again."
    fi
fi

chown root:"$SERVICE_USER" "$CONFIG_DIR" "$CONFIG_FILE"
chmod 750 "$CONFIG_DIR"
chmod 640 "$CONFIG_FILE"

# ---------------------------------------------------------------------------
# Log directory
# ---------------------------------------------------------------------------
log "Creating $LOG_DIR_PATH ..."
mkdir -p "$LOG_DIR_PATH"
chown "$SERVICE_USER:$SERVICE_USER" "$LOG_DIR_PATH"
chmod 750 "$LOG_DIR_PATH"

# ---------------------------------------------------------------------------
# systemd unit
# ---------------------------------------------------------------------------
log "Installing sensecap-cwop-publisher.service ..."
# Set first: a failed write still leaves a changed file to undo.
INSTALLED_SERVICE_UNIT=1
sed -e "s#@@SERVICE_USER@@#$SERVICE_USER#g" \
    -e "s#@@SERVICE_GROUP@@#$SERVICE_USER#g" \
    -e "s#@@CONFIG_PATH@@#$CONFIG_FILE#g" \
    -e "s#@@INSTALL_DIR@@#$INSTALL_DIR#g" \
    "$INSTALL_DIR/daemons/publishers/cwop/installer/sensecap-cwop-publisher.service" > "$SERVICE_UNIT_PATH"

systemctl daemon-reload

log "Enabling and starting sensecap-cwop-publisher ..."
systemctl enable sensecap-cwop-publisher >/dev/null
ENABLED_SERVICE=1
systemctl restart sensecap-cwop-publisher

sleep 1
if ! systemctl is-active --quiet sensecap-cwop-publisher; then
    journalctl -u sensecap-cwop-publisher --no-pager -n 30 || true
    die "sensecap-cwop-publisher did not start — see the journal output above."
fi

# ---------------------------------------------------------------------------
# Done
# ---------------------------------------------------------------------------
INSTALL_SUCCEEDED=1
if [[ -n "$BACKUP_DIR" ]]; then
    rm -rf "$BACKUP_DIR"
fi
echo
log "Install complete."
echo "  Daemon directory: $INSTALL_DIR/daemons"
echo "  Config file:      $CONFIG_FILE  (edit this if you haven't already, then: systemctl restart sensecap-cwop-publisher)"
echo "  Log file:         $LOG_DIR_PATH/sensecap-cwop-publisher.log"
echo "  Watching:         /var/tmp/SenseCAP.data (written by the SenseCAP Poller — install it too if you haven't)"
echo "  Status:            bash $INSTALL_DIR/daemons/publishers/cwop/scripts/cwop-publisher-status.sh"
