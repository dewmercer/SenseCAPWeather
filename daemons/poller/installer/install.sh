#!/usr/bin/env bash
#
# daemons/poller/installer/install.sh
#
# Purpose:
#   Install the SenseCAP Weather Poller daemon on Ubuntu 26 Server (or any
#   systemd-based Debian/Ubuntu host). Exits 0 on success or --help,
#   non-zero on any failure.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
#
# What it does:
#   1. Installs python3 (stdlib only — no pip packages needed, matching
#      the rest of this repo).
#   2. Syntax-checks daemons/include/src and daemons/poller/src.
#   3. Creates an unprivileged system account (default: "sensecap") that
#      the daemon runs as.
#   4. Deploys a clean copy of daemons/include and daemons/poller to an
#      install directory (default /opt/sensecap-weather).
#   5. Creates /etc/sensecap-weather/poller.ini from the example template,
#      prompting for the Device EUI / Application ID / API Key / polling
#      interval, then locks the file down to be readable only by the
#      service account.
#   6. Creates /var/log/sensecap-weather, owned by the service account.
#   7. Installs a systemd unit (sensecap-poller.service), enables it, and
#      starts it.
#
# Re-running is safe — it re-syncs code changes without touching an
# already-configured poller.ini.
#
# If any step fails, everything this run created is undone (daemons/
# REQUIREMENTS.md: "A failed install will undo any changes made up to the
# failure") — see rollback() below. When upgrading, that means the
# previous code, config, permissions and service are all put back as they
# were, and the service is restarted on the previous code.
#
# Usage (from a clone of this repo):
#   sudo bash daemons/poller/installer/install.sh
#
# Options:
#   --install-dir DIR       Where to deploy the app (default: /opt/sensecap-weather)
#   --source-dir DIR        Local repo checkout to deploy from (default:
#                            auto-detected from this script's own location)
#   --repo-url URL          Instead of --source-dir, git clone this URL to
#                            use as the source (requires network/auth access)
#   --branch NAME            Branch to clone with --repo-url (default: main)
#   --service-user NAME       System account to run the daemon as (default: sensecap)
#   --device-eui EUI            SenseCAP device EUI — skips the interactive prompt
#   --api-id ID                   SenseCAP Application (API) ID — skips its prompt
#   --api-key KEY                   SenseCAP API Key — skips its prompt
#   --poll-interval SECONDS           Polling interval in seconds (min 360,
#                                      i.e. 6 minutes) — skips its prompt
#   --non-interactive                  Never prompt; leave any value not given
#                                       via the flags above as a placeholder
#   -h, --help                          Show this help
set -euo pipefail

# ---------------------------------------------------------------------------
# Defaults / argument parsing
# ---------------------------------------------------------------------------
# Directory the app is deployed to (--install-dir).
INSTALL_DIR="/opt/sensecap-weather"
# Repo checkout to deploy from (--source-dir); empty = auto-detect.
SOURCE_DIR=""
# Git URL to clone as the source (--repo-url); empty = none.
REPO_URL=""
# Branch cloned with --repo-url.
BRANCH="main"
# System account the daemon runs as (--service-user).
SERVICE_USER="sensecap"
# 1 = never prompt (--non-interactive); 0 or 1.
NON_INTERACTIVE=0
# SenseCAP device EUI (--device-eui).
DEVICE_EUI=""
# SenseCAP Application (API) ID (--api-id).
API_ID=""
# SenseCAP API key (--api-key).
API_KEY=""
# Polling interval in seconds (--poll-interval); at least
# MIN_POLL_INTERVAL_SECONDS.
POLL_INTERVAL=""

# Smallest accepted polling interval, in seconds (6 minutes).
MIN_POLL_INTERVAL_SECONDS=360

# usage: print this script's header comment as help text on stdout.
# Takes no arguments; returns awk's exit status.
usage() { awk '/^#!/{next} /^set -euo pipefail/{exit} {sub(/^# ?/,""); print}' "$0"; }

while [[ $# -gt 0 ]]; do
    case "$1" in
        --install-dir) INSTALL_DIR="$2"; shift 2 ;;
        --source-dir) SOURCE_DIR="$2"; shift 2 ;;
        --repo-url) REPO_URL="$2"; shift 2 ;;
        --branch) BRANCH="$2"; shift 2 ;;
        --service-user) SERVICE_USER="$2"; shift 2 ;;
        --device-eui) DEVICE_EUI="$2"; shift 2 ;;
        --api-id) API_ID="$2"; shift 2 ;;
        --api-key) API_KEY="$2"; shift 2 ;;
        --poll-interval) POLL_INTERVAL="$2"; shift 2 ;;
        --non-interactive) NON_INTERACTIVE=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) echo "Unknown option: $1" >&2; usage; exit 1 ;;
    esac
done

# log: print a progress message. $1..: message text. Returns 0.
log()  { echo -e "\033[1;32m==>\033[0m $*"; }
# warn: print a warning to stderr. $1..: message text. Returns 0.
warn() { echo -e "\033[1;33m==> WARNING:\033[0m $*" >&2; }
# die: print an error to stderr and exit the script with status 1.
# $1..: message text.
die()  { echo -e "\033[1;31m==> ERROR:\033[0m $*" >&2; exit 1; }

# ---------------------------------------------------------------------------
# Rollback bookkeeping — daemons/REQUIREMENTS.md: "A failed install will
# undo any changes made up to the failure." Each step below flips one of
# these flags (or appends to ROLLBACK_PATHS) only once it has actually made
# a change, so rollback() only undoes what this run really did.
# ---------------------------------------------------------------------------
# Rollback flag, 0 or 1: this run created the service account.
CREATED_SERVICE_USER=0
# Rollback flag, 0 or 1: INSTALL_DIR existed before this run.
INSTALL_DIR_PREEXISTED=0
# Rollback flag, 0 or 1: CONFIG_DIR existed before this run.
CONFIG_DIR_PREEXISTED=0
# Rollback flag, 0 or 1: LOG_DIR_PATH existed before this run.
LOG_DIR_PREEXISTED=0
# 1 once this run has started writing the unit file, else 0.
INSTALLED_SERVICE_UNIT=0
# Rollback flag, 0 or 1: this run enabled the service.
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
# 1 once the install has finished, which disables rollback; 0 or 1.
INSTALL_SUCCEEDED=0

# Where this daemon's systemd unit is installed.
SERVICE_UNIT_PATH="/etc/systemd/system/sensecap-poller.service"
# Configuration directory shared by all SenseCAP daemons.
CONFIG_DIR="/etc/sensecap-weather"
# This daemon's configuration file.
CONFIG_FILE="$CONFIG_DIR/poller.ini"
# Log directory shared by all SenseCAP daemons.
LOG_DIR_PATH="/var/log/sensecap-weather"

# rollback: EXIT trap that undoes what this run changed, unless the install
# succeeded. Reads the rollback flags above; takes no arguments; returns 0.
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
        systemctl stop sensecap-poller >/dev/null 2>&1 || true
        if [[ "$SERVICE_UNIT_PREEXISTED" -eq 0 ]]; then
            systemctl disable sensecap-poller >/dev/null 2>&1 || true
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
            systemctl enable sensecap-poller >/dev/null 2>&1 || reverted=0
        elif [[ "$SERVICE_UNIT_PREEXISTED" -eq 1 ]]; then
            systemctl disable sensecap-poller >/dev/null 2>&1 || true
        fi
    fi
    if [[ "$ENABLED_SERVICE" -eq 1 && "$SERVICE_WAS_RUNNING" -eq 1 ]]; then
        if ! systemctl restart sensecap-poller >/dev/null 2>&1; then
            reverted=0
            warn "Couldn't restart sensecap-poller — check: systemctl status sensecap-poller"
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
    if systemctl is-enabled --quiet sensecap-poller 2>/dev/null; then
        SERVICE_WAS_ENABLED=1
    fi
    case "$(systemctl is-active sensecap-poller 2>/dev/null || true)" in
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

if [[ -n "$POLL_INTERVAL" && "$POLL_INTERVAL" -lt "$MIN_POLL_INTERVAL_SECONDS" ]]; then
    die "--poll-interval must be at least $MIN_POLL_INTERVAL_SECONDS seconds (6 minutes)."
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
    # Auto-detect: this script lives at <repo>/daemons/poller/installer/install.sh
    # Directory holding this script.
    SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
    SOURCE_DIR="$(cd "$SCRIPT_DIR/../../.." && pwd)"
fi

[[ -f "$SOURCE_DIR/daemons/poller/src/poller.py" ]] || \
    die "Couldn't find daemons/poller/src/poller.py under '$SOURCE_DIR' — pass --source-dir or --repo-url."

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
python3 -m py_compile "$SOURCE_DIR"/daemons/include/src/*.py "$SOURCE_DIR"/daemons/poller/src/*.py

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
# Only daemons/include and daemons/poller are needed at runtime (poller.py
# adds daemons/include/src to sys.path relative to its own location, which
# only works if that relative layout is preserved — see the rest of this
# repo, e.g. daemons/ is deployed as a whole rather than flattened).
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
chmod 755 "$INSTALL_DIR"/daemons/poller/src/*.py "$INSTALL_DIR"/daemons/poller/scripts/*.sh

# ---------------------------------------------------------------------------
# Config file — create from template, then prompt for (or take from flags)
# the SenseCAP credentials and polling interval, and write them in.
# ---------------------------------------------------------------------------

if [[ ! -f "$CONFIG_FILE" ]]; then
    log "Creating $CONFIG_FILE from template ..."
    mkdir -p "$CONFIG_DIR"
    cp "$INSTALL_DIR/daemons/poller/installer/config.ini.example" "$CONFIG_FILE"

    if [[ "$NON_INTERACTIVE" -eq 0 && -t 0 ]]; then
        echo
        echo "Enter your SenseCAP credentials (SenseCAP Portal: Security ->"
        echo "Access API keys -> Create Access Key)."
        [[ -z "$DEVICE_EUI" ]] && read -rp "  Device EUI: " DEVICE_EUI
        [[ -z "$API_ID" ]] && read -rp "  Application ID (api_id): " API_ID
        [[ -z "$API_KEY" ]] && read -rp "  API Key (api_key): " API_KEY
        if [[ -z "$POLL_INTERVAL" ]]; then
            while true; do
                read -rp "  Polling interval in seconds (minimum $MIN_POLL_INTERVAL_SECONDS): " POLL_INTERVAL
                [[ -z "$POLL_INTERVAL" ]] && POLL_INTERVAL="$MIN_POLL_INTERVAL_SECONDS" && break
                if [[ "$POLL_INTERVAL" =~ ^[0-9]+$ ]] && [[ "$POLL_INTERVAL" -ge "$MIN_POLL_INTERVAL_SECONDS" ]]; then
                    break
                fi
                echo "    Must be a whole number >= $MIN_POLL_INTERVAL_SECONDS."
                POLL_INTERVAL=""
            done
        fi
    fi
    [[ -z "$POLL_INTERVAL" ]] && POLL_INTERVAL="$MIN_POLL_INTERVAL_SECONDS"
    if [[ "$POLL_INTERVAL" -lt "$MIN_POLL_INTERVAL_SECONDS" ]]; then
        warn "Polling interval $POLL_INTERVAL is below the minimum — using $MIN_POLL_INTERVAL_SECONDS instead."
        POLL_INTERVAL="$MIN_POLL_INTERVAL_SECONDS"
    fi

    log "Writing credentials into $(basename "$CONFIG_FILE") ..."
    SENSECAP_DEVICE_EUI="$DEVICE_EUI" SENSECAP_API_ID="$API_ID" SENSECAP_API_KEY="$API_KEY" \
        SENSECAP_POLL_INTERVAL="$POLL_INTERVAL" \
        python3 - "$CONFIG_FILE" <<'PYEOF'
import os
import sys

path = sys.argv[1]
with open(path) as f:
    content = f.read()

replacements = {
    "YOUR_DEVICE_EUI": os.environ.get("SENSECAP_DEVICE_EUI", ""),
    "YOUR_API_ID": os.environ.get("SENSECAP_API_ID", ""),
    "YOUR_ACCESS_API_KEY": os.environ.get("SENSECAP_API_KEY", ""),
    "poll_interval_seconds = 360": f"poll_interval_seconds = {os.environ.get('SENSECAP_POLL_INTERVAL', '360')}",
}
for placeholder, value in replacements.items():
    if value:
        content = content.replace(placeholder, value)

with open(path, "w") as f:
    f.write(content)
PYEOF

    if [[ -z "$DEVICE_EUI" || -z "$API_ID" || -z "$API_KEY" ]]; then
        warn "Some credentials were left blank — edit $CONFIG_FILE to fill them in, then run: systemctl restart sensecap-poller"
    fi
else
    log "$CONFIG_FILE already exists — leaving it untouched."
    if [[ -n "$DEVICE_EUI$API_ID$API_KEY$POLL_INTERVAL" ]]; then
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
log "Installing sensecap-poller.service ..."
# Set first: a failed write still leaves a changed file to undo.
INSTALLED_SERVICE_UNIT=1
sed -e "s#@@SERVICE_USER@@#$SERVICE_USER#g" \
    -e "s#@@SERVICE_GROUP@@#$SERVICE_USER#g" \
    -e "s#@@CONFIG_PATH@@#$CONFIG_FILE#g" \
    -e "s#@@INSTALL_DIR@@#$INSTALL_DIR#g" \
    "$INSTALL_DIR/daemons/poller/installer/sensecap-poller.service" > "$SERVICE_UNIT_PATH"

systemctl daemon-reload

log "Enabling and starting sensecap-poller ..."
systemctl enable sensecap-poller >/dev/null
ENABLED_SERVICE=1
systemctl restart sensecap-poller

sleep 1
if ! systemctl is-active --quiet sensecap-poller; then
    journalctl -u sensecap-poller --no-pager -n 30 || true
    die "sensecap-poller did not start — see the journal output above."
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
echo "  Config file:      $CONFIG_FILE  (edit this if you haven't already, then: systemctl restart sensecap-poller)"
echo "  Log file:         $LOG_DIR_PATH/sensecap-poller.log"
echo "  Data file:        /var/tmp/SenseCAP.data (written after the first successful poll)"
echo "  Status:            bash $INSTALL_DIR/daemons/poller/scripts/poller-status.sh"
