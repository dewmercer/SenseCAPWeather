#!/usr/bin/env bash
# scripts/ci/check_repo_hygiene.sh
#
# Purpose:
#   Refuses to let credentials, signing material or private keys into the
#   repository. One script shared by the pre-commit hook (.githooks/pre-commit,
#   `--staged`) and CI (.github/workflows/ci.yml, whole tree), so the two can't
#   drift apart. It complements GitHub secret scanning, which only sees a
#   secret after it has been pushed.
#
# Usage:
#   scripts/ci/check_repo_hygiene.sh [--staged]
#     (no flag)  check every tracked file
#     --staged   check only what is staged for commit (files added/changed, and
#                the lines added to them)
#
# Exit status: 0 when clean, 1 when a problem is found (each is printed).
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT

set -euo pipefail

# Run from the repo root whatever the caller's working directory.
cd "$(git rev-parse --show-toplevel)"

# "all" checks the whole tracked tree; "staged" only the index. Valid: all, staged.
MODE="all"
if [ "${1:-}" = "--staged" ]; then
  MODE="staged"
fi

# Paths that must never be committed: signing keys/profiles, real config files
# (only the *.example copies belong in git), and env files. Extended regex,
# matched against the whole repo-relative path.
FORBIDDEN_PATHS='(^|/)(keystore\.properties|\.env|\.env\..*)$|\.(jks|keystore|p12|pfx|mobileprovision|provisionprofile)$|(^|/)(id_rsa|id_ed25519)$|(^|/)config\.ini$|(^|/)[a-z_]+_publisher\.ini$|(^|/)poller\.ini$'

# Lines that look like a secret. Extended regex, matched against added content only.
SECRET_PATTERNS='-----BEGIN ([A-Z]+ )?PRIVATE KEY-----|AKIA[0-9A-Z]{16}|gh[pousr]_[A-Za-z0-9]{36,}|github_pat_[A-Za-z0-9_]{50,}|xox[baprs]-[A-Za-z0-9-]{10,}|sk-ant-[A-Za-z0-9_-]{20,}'

# The largest file (bytes) that may be newly staged: 5 MiB. Bigger assets belong in a release.
MAX_NEW_FILE_BYTES=5242880

# Number of problems found so far.
problems=0

# Prints a problem and counts it.
# Arguments: $1 = the message.
# Returns (exit status): 0.
report() {
  echo "hygiene: $1" >&2
  problems=$((problems + 1))
}

if [ "$MODE" = "staged" ]; then
  paths=$(git diff --cached --name-only --diff-filter=ACMR)
else
  paths=$(git ls-files)
fi

# 1. Forbidden paths.
while IFS= read -r path; do
  [ -z "$path" ] && continue
  if grep -Eq "$FORBIDDEN_PATHS" <<< "$path"; then
    report "refusing to commit $path (credentials/signing material; only *.example files belong in git)"
  fi
done <<< "$paths"

# 2. Secret-looking content.
if [ "$MODE" = "staged" ]; then
  added=$(git diff --cached -U0 --diff-filter=ACMR | grep -E '^\+[^+]' || true)
  if grep -Eq -e "$SECRET_PATTERNS" <<< "$added"; then
    report "staged changes contain something that looks like a secret:"
    printf '%s\n' "$added" | grep -E -e "$SECRET_PATTERNS" | sed -E 's/^\+/    /' | cut -c1-120 >&2
  fi
else
  # Tracked text files only (-I skips binaries); tests may hold fake keys, so list matches for review.
  hits=$(git grep -InE -e "$SECRET_PATTERNS" -- . ':!scripts/ci/check_repo_hygiene.sh' || true)
  if [ -n "$hits" ]; then
    report "tracked files contain something that looks like a secret:"
    printf '%s\n' "$hits" | cut -c1-140 >&2
  fi
fi

# 3. Large new files (staged mode only: existing assets are already accepted).
if [ "$MODE" = "staged" ]; then
  added_paths=$(git diff --cached --name-only --diff-filter=A)
  while IFS= read -r path; do
    [ -z "$path" ] && continue
    if grep -qxF "$path" <<< "$added_paths"; then
      size=$(git cat-file -s ":$path")
      if [ "$size" -gt "$MAX_NEW_FILE_BYTES" ]; then
        report "$path is $((size / 1048576)) MiB; keep new files under 5 MiB (attach big files to a release instead)"
      fi
    fi
  done <<< "$paths"
fi

if [ "$problems" -gt 0 ]; then
  exit 1
fi
echo "hygiene: ok ($MODE)"
