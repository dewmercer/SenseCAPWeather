#!/usr/bin/env bash
# scripts/setup_git_hooks.sh
#
# Purpose:
#   Points this clone's git at the versioned hooks in .githooks/ (pre-commit,
#   commit-msg, pre-push). Run once per clone: `bash scripts/setup_git_hooks.sh`.
#   Undo with `git config --unset core.hooksPath`.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT

# Exit status: 0 on success, non-zero if any command fails.
set -euo pipefail
cd "$(git rev-parse --show-toplevel)"
chmod +x .githooks/* scripts/ci/check_repo_hygiene.sh
git config core.hooksPath .githooks
echo "Git hooks enabled (core.hooksPath = .githooks): pre-commit, commit-msg, pre-push."
