#!/usr/bin/env bash
# daemons/publishers/mqtt/installer/install.sh
#
# Purpose:
#   Installs the MQTT publisher as a systemd service on Debian/Ubuntu, undoing
#   its changes if any step fails.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# install.sh — install the SenseCAP MQTT Publisher daemon
# on Ubuntu 26 Server (or any systemd-based Debian/Ubuntu host).
#
# What it does:
#   1. Installs python3 (stdlib only — no pip packages needed, matching
#      the rest of this repo).
#   2. Syntax-checks daemons/include/src and
#      daemons/publishers/mqtt/src.
#   3. Creates an unprivileged system account (default: "sensecap" — the
#      same default the SenseCAP Poller installer uses, since both
#      daemons are designed to share one host-wide account; see "Sharing
#      a host with the poller" below) that the daemon runs as.
#   4. Deploys a clean copy of the whole daemons/ tree to an install
#      directory (default /opt/sensecap-weather) — not just this
#      daemon's own subtree, same reasoning as
#      daemons/poller/installer/install.sh: this daemon's own
#      sys.path setup expects daemons/include to sit alongside it at a
#      fixed relative location.
#   5. Creates /etc/sensecap-weather/mqtt_publisher.ini from the example
#      template, prompting for the MQTT broker's host/port/user name/
#      password and the check interval, then locks the file down to be
#      readable only by the service account.
#   6. Creates /var/log/sensecap-weather, owned by the service account
#      (reused as-is if the poller has already created it).
#   7. Installs a systemd unit (sensecap-mqtt-publisher.service), enables
#      it, and starts it.
#
# Re-running is safe — it re-syncs code changes without touching an
# already-configured mqtt_publisher.ini, and without touching any of this
# daemon's own runtime state under /var/tmp either (the last-published
# marker) — only uninstall.sh deletes that, so a reinstall/upgrade doesn't
# re-publish a reading already sent.
#
# If any step fails, everything this run created is undone (daemons/
# REQUIREMENTS.md: "A failed install will undo any changes made up to the
# failure") — see rollback() below. When upgrading, that means the
# previous code, config, permissions and service are all put back as they
# were, and the service is restarted on the previous code.
#
# Sharing a host with the poller: /opt/sensecap-weather,
# /etc/sensecap-weather, and /var/log/sensecap-weather are host-wide,
# shared by every SenseCAP Weather daemon (daemons/README.md) — installing
# this daemon after the poller reuses what the poller's installer already
# created (service account, install dir, config dir, log dir) rather than
# creating a second, conflicting copy. Uninstalling is the corresponding
# concern uninstall.sh has to get right — see its own header comment.
#
# Usage (from a clone of this repo):
#   sudo bash daemons/publishers/mqtt/installer/install.sh
#
# Options:
#   --install-dir DIR       Where to deploy the app (default: /opt/sensecap-weather)
#   --source-dir DIR        Local repo checkout to deploy from (default:
#                            auto-detected from this script's own location)
#   --repo-url URL          Instead of --source-dir, git clone this URL to
#                            use as the source (requires network/auth access)
#   --branch NAME            Branch to clone with --repo-url (default: main)
#   --service-user NAME       System account to run the daemon as (default: sensecap)
#   --mqtt-host HOST             MQTT broker host (default localhost) — skips its prompt
#   --mqtt-port PORT               MQTT broker port (default 1883) — skips its prompt
#   --mqtt-username USER             Broker user name — skips its prompt
#   --mqtt-password PW                 Broker password — skips its prompt
#   --check-interval SECONDS           Check interval in seconds (min 10) —
#                                        skips its prompt
#   --non-interactive                    Never prompt; leave any value not given
#                                         via the flags above as a placeholder
#   -h, --help                            Show this help
set -euo pipefail

# ---------------------------------------------------------------------------
# Defaults / argument parsing
# ---------------------------------------------------------------------------
# Directory the app is deployed to (absolute path).
INSTALL_DIR="/opt/sensecap-weather"
# Repo checkout to deploy from; empty means auto-detect.
SOURCE_DIR=""
# Git URL to clone instead of using SOURCE_DIR; empty for none.
REPO_URL=""
# Branch cloned from REPO_URL.
BRANCH="main"
# System account the daemon runs as.
SERVICE_USER="sensecap"
# 1 to never prompt, 0 to prompt when stdin is a terminal.
NON_INTERACTIVE=0
# Broker host; empty for localhost.
MQTT_HOST=""
# Broker port (1-65535); empty for 1883.
MQTT_PORT=""
# Broker user name; empty for anonymous.
MQTT_USERNAME=""
# Broker password; needs a user name.
MQTT_PASSWORD=""
# Check interval in seconds (>= MIN_CHECK_INTERVAL_SECONDS); empty if not given.
CHECK_INTERVAL=""

# Smallest accepted check interval, in seconds; matches src/config.py.
MIN_CHECK_INTERVAL_SECONDS=10

# usage: print this script's header comment as the help text.
# Arguments: none. Returns: awk's exit status (0 on success).
usage() { awk '/^#!/{next} /^set -euo pipefail/{exit} {sub(/^# ?/,""); print}' "$0"; }

while [[ $# -gt 0 ]]; do
    case "$1" in
        --install-dir) INSTALL_DIR="$2"; shift 2 ;;
        --source-dir) SOURCE_DIR="$2"; shift 2 ;;
        --repo-url) REPO_URL="$2"; shift 2 ;;
        --branch) BRANCH="$2"; shift 2 ;;
        --service-user) SERVICE_USER="$2"; shift 2 ;;
        --mqtt-host) MQTT_HOST="$2"; shift 2 ;;
        --mqtt-port) MQTT_PORT="$2"; shift 2 ;;
        --mqtt-username) MQTT_USERNAME="$2"; shift 2 ;;
        --mqtt-password) MQTT_PASSWORD="$2"; shift 2 ;;
        --check-interval) CHECK_INTERVAL="$2"; shift 2 ;;
        --non-interactive) NON_INTERACTIVE=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) echo "Unknown option: $1" >&2; usage; exit 1 ;;
    esac
done

# log: print $* to stdout with a green "==>" prefix. Returns 0 on success.
log()  { echo -e "\033[1;32m==>\033[0m $*"; }
# warn: print $* to stderr as a warning. Returns 0 on success.
warn() { echo -e "\033[1;33m==> WARNING:\033[0m $*" >&2; }
# die: print $* to stderr as an error, then exit the script with status 1.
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
# Rollback flags, each 0 or 1.
# 1 once this run has created the service account.
CREATED_SERVICE_USER=0
# 1 if the install directory existed before this run.
INSTALL_DIR_PREEXISTED=0
# 1 if the config directory existed before this run.
CONFIG_DIR_PREEXISTED=0
# 1 if the log directory existed before this run.
LOG_DIR_PREEXISTED=0
# 1 once this run has started writing the unit file, else 0.
INSTALLED_SERVICE_UNIT=0
# 1 once this run has enabled the service.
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
# 1 once the install is complete, which disables rollback.
INSTALL_SUCCEEDED=0

# Where this daemon's systemd unit file is installed.
SERVICE_UNIT_PATH="/etc/systemd/system/sensecap-mqtt-publisher.service"
# Config directory shared by every SenseCAP daemon.
CONFIG_DIR="/etc/sensecap-weather"
# This daemon's .ini file.
CONFIG_FILE="$CONFIG_DIR/mqtt_publisher.ini"
# Log directory shared by every SenseCAP daemon.
LOG_DIR_PATH="/var/log/sensecap-weather"

# rollback: EXIT trap. Undoes whatever this run changed, according to the
# flags above; does nothing once INSTALL_SUCCEEDED is 1.
# Arguments: none. Returns: 0; individual cleanup failures of systemctl and
# userdel are ignored.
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
        systemctl stop sensecap-mqtt-publisher >/dev/null 2>&1 || true
        if [[ "$SERVICE_UNIT_PREEXISTED" -eq 0 ]]; then
            systemctl disable sensecap-mqtt-publisher >/dev/null 2>&1 || true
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
            systemctl enable sensecap-mqtt-publisher >/dev/null 2>&1 || reverted=0
        elif [[ "$SERVICE_UNIT_PREEXISTED" -eq 1 ]]; then
            systemctl disable sensecap-mqtt-publisher >/dev/null 2>&1 || true
        fi
    fi
    if [[ "$ENABLED_SERVICE" -eq 1 && "$SERVICE_WAS_RUNNING" -eq 1 ]]; then
        if ! systemctl restart sensecap-mqtt-publisher >/dev/null 2>&1; then
            reverted=0
            warn "Couldn't restart sensecap-mqtt-publisher — check: systemctl status sensecap-mqtt-publisher"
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
    if systemctl is-enabled --quiet sensecap-mqtt-publisher 2>/dev/null; then
        SERVICE_WAS_ENABLED=1
    fi
    case "$(systemctl is-active sensecap-mqtt-publisher 2>/dev/null || true)" in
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

if [[ -n "$MQTT_PORT" ]] && ! [[ "$MQTT_PORT" =~ ^[0-9]+$ && "$MQTT_PORT" -ge 1 && "$MQTT_PORT" -le 65535 ]]; then
    die "--mqtt-port must be a whole number from 1 to 65535."
fi

if [[ -n "$MQTT_PASSWORD" && -z "$MQTT_USERNAME" ]]; then
    die "--mqtt-password needs --mqtt-username too (MQTT only sends a password with a user name)."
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
    # <repo>/daemons/publishers/mqtt/installer/install.sh
    SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
    SOURCE_DIR="$(cd "$SCRIPT_DIR/../../../.." && pwd)"
fi

[[ -f "$SOURCE_DIR/daemons/publishers/mqtt/src/publisher.py" ]] || \
    die "Couldn't find daemons/publishers/mqtt/src/publisher.py under '$SOURCE_DIR' — pass --source-dir or --repo-url."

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
    "$SOURCE_DIR"/daemons/publishers/mqtt/src/*.py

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
# The whole daemons/ tree is synced (not just daemons/publishers/
# mqtt and daemons/include) — same reasoning as
# daemons/poller/installer/install.sh: it's harmless (and, if the poller
# is also installed here, brings it up to date too) since it's always the
# same source tree either installer would sync.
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
    "$INSTALL_DIR"/daemons/publishers/mqtt/src/*.py \
    "$INSTALL_DIR"/daemons/publishers/mqtt/scripts/*.sh

# ---------------------------------------------------------------------------
# Config file — create from template, then prompt for (or take from flags)
# the MQTT broker details and check interval, and write them in.
# ---------------------------------------------------------------------------

if [[ ! -f "$CONFIG_FILE" ]]; then
    log "Creating $CONFIG_FILE from template ..."
    mkdir -p "$CONFIG_DIR"
    cp "$INSTALL_DIR/daemons/publishers/mqtt/installer/config.ini.example" "$CONFIG_FILE"

    if [[ "$NON_INTERACTIVE" -eq 0 && -t 0 ]]; then
        echo
        echo "Enter the MQTT broker Home Assistant's MQTT integration uses, and the"
        echo "login this publisher should use on it (leave the user name blank only if"
        echo "the broker allows anonymous clients)."
        [[ -z "$MQTT_HOST" ]] && read -rp "  Broker host (default localhost): " MQTT_HOST
        if [[ -z "$MQTT_PORT" ]]; then
            while true; do
                read -rp "  Broker port (default 1883): " MQTT_PORT
                [[ -z "$MQTT_PORT" ]] && break
                [[ "$MQTT_PORT" =~ ^[0-9]+$ && "$MQTT_PORT" -ge 1 && "$MQTT_PORT" -le 65535 ]] && break
                echo "    Must be a whole number from 1 to 65535."
                MQTT_PORT=""
            done
        fi
        [[ -z "$MQTT_USERNAME" ]] && read -rp "  User name: " MQTT_USERNAME
        if [[ -z "$MQTT_PASSWORD" && -n "$MQTT_USERNAME" ]]; then
            read -rsp "  Password: " MQTT_PASSWORD
            echo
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
    [[ -z "$CHECK_INTERVAL" ]] && CHECK_INTERVAL="60"
    if [[ "$CHECK_INTERVAL" -lt "$MIN_CHECK_INTERVAL_SECONDS" ]]; then
        warn "Check interval $CHECK_INTERVAL is below the minimum — using $MIN_CHECK_INTERVAL_SECONDS instead."
        CHECK_INTERVAL="$MIN_CHECK_INTERVAL_SECONDS"
    fi

    log "Writing credentials into $(basename "$CONFIG_FILE") ..."
    MQTT_HOST="$MQTT_HOST" MQTT_PORT="$MQTT_PORT" MQTT_USERNAME="$MQTT_USERNAME" \
        MQTT_PASSWORD="$MQTT_PASSWORD" MQTT_CHECK_INTERVAL="$CHECK_INTERVAL" \
        python3 - "$CONFIG_FILE" <<'PYEOF'
import os
import sys

# The .ini file to edit in place.
path = sys.argv[1]
# content: the .ini text; rewritten below.
# Raises OSError if the file can't be read or written.
with open(path) as f:
    content = f.read()

# Whole "key = value" lines are replaced (rather than placeholders inside
# them) so a blank answer can blank a value, e.g. no login for an
# anonymous broker. Host and port keep the template's defaults when blank.
# Broker user name; empty means anonymous, which also blanks the password.
username = os.environ.get("MQTT_USERNAME", "")
# Template text -> what replaces it.
replacements = {
    "host = localhost": f"host = {os.environ.get('MQTT_HOST') or 'localhost'}",
    "port = 1883": f"port = {os.environ.get('MQTT_PORT') or '1883'}",
    "username = YOUR_MQTT_USERNAME": f"username = {username}",
    "password = YOUR_MQTT_PASSWORD":
        f"password = {os.environ.get('MQTT_PASSWORD', '') if username else ''}",
    "check_interval_seconds = 60":
        f"check_interval_seconds = {os.environ.get('MQTT_CHECK_INTERVAL') or '60'}",
}
for line, value in replacements.items():
    content = content.replace(line, value, 1)

with open(path, "w") as f:
    f.write(content)
PYEOF

    if [[ -z "$MQTT_USERNAME" ]]; then
        warn "No broker user name given, so the publisher will connect anonymously. If the broker needs a login, edit $CONFIG_FILE, then run: systemctl restart sensecap-mqtt-publisher"
    fi
else
    log "$CONFIG_FILE already exists — leaving it untouched."
    if [[ -n "$MQTT_HOST$MQTT_PORT$MQTT_USERNAME$MQTT_PASSWORD$CHECK_INTERVAL" ]]; then
        warn "Ignoring credential/interval flags: $CONFIG_FILE already exists." \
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
log "Installing sensecap-mqtt-publisher.service ..."
# Set first: a failed write still leaves a changed file to undo.
INSTALLED_SERVICE_UNIT=1
sed -e "s#@@SERVICE_USER@@#$SERVICE_USER#g" \
    -e "s#@@SERVICE_GROUP@@#$SERVICE_USER#g" \
    -e "s#@@CONFIG_PATH@@#$CONFIG_FILE#g" \
    -e "s#@@INSTALL_DIR@@#$INSTALL_DIR#g" \
    "$INSTALL_DIR/daemons/publishers/mqtt/installer/sensecap-mqtt-publisher.service" > "$SERVICE_UNIT_PATH"

systemctl daemon-reload

log "Enabling and starting sensecap-mqtt-publisher ..."
systemctl enable sensecap-mqtt-publisher >/dev/null
ENABLED_SERVICE=1
systemctl restart sensecap-mqtt-publisher

sleep 1
if ! systemctl is-active --quiet sensecap-mqtt-publisher; then
    journalctl -u sensecap-mqtt-publisher --no-pager -n 30 || true
    die "sensecap-mqtt-publisher did not start — see the journal output above."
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
echo "  Config file:      $CONFIG_FILE  (edit this if you haven't already, then: systemctl restart sensecap-mqtt-publisher)"
echo "  Log file:         $LOG_DIR_PATH/sensecap-mqtt-publisher.log"
echo "  Watching:         /var/tmp/SenseCAP.data (written by the SenseCAP Poller — install it too if you haven't)"
echo "  Status:            bash $INSTALL_DIR/daemons/publishers/mqtt/scripts/mqtt-publisher-status.sh"
