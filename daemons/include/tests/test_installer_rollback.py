# daemons/include/tests/test_installer_rollback.py
#
# Purpose:
#   Tests the rollback that every daemon's installer/install.sh runs when an
#   install fails: folders that were there before must survive, and folders
#   the failed run made itself must be removed.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
"""Rollback tests for the daemon installers.

Each test cuts the rollback section (flags, rollback() and its trap) out of
an install.sh, points its paths at a temporary directory and runs it in bash.
Nothing outside that directory is touched and no root access is needed.
"""

import glob
import os
import subprocess
import tempfile
import unittest

# The daemons/ directory, three levels up from this file.
DAEMONS_DIR = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

# Every daemon's installer, found by pattern so new daemons are covered.
INSTALLERS = sorted(
    glob.glob(os.path.join(DAEMONS_DIR, "*", "installer", "install.sh"))
    + glob.glob(os.path.join(DAEMONS_DIR, "publishers", "*", "installer", "install.sh"))
)

# The folders all the daemons share, as written in the installers, each mapped
# to its stand-in name inside the temporary directory.
SHARED_DIRS = {
    "/opt/sensecap-weather": "opt",
    "/etc/sensecap-weather": "etc",
    "/var/log/sensecap-weather": "log",
}


def run_failed_install(installer, root, during_install=""):
    """Runs an installer's rollback section as if the install then failed.

    Args:
        installer: path of an install.sh.
        root: temporary directory that stands in for the filesystem.
        during_install: bash commands run between the trap being set and the
            failure, standing for the work done before the install failed.

    Returns:
        The subprocess.CompletedProcess of the bash run (exit status 1).

    Raises:
        ValueError: if the script has no CREATED_SERVICE_USER=0 or
            trap rollback EXIT line.
        OSError: if the script can't be read or bash can't be run.
    """
    with open(installer, encoding="utf-8") as handle:
        script = handle.read()
    start = script.index("\nCREATED_SERVICE_USER=0")
    end = script.index("\ntrap rollback EXIT") + len("\ntrap rollback EXIT")
    section = script[start:end]
    for real, stand_in in SHARED_DIRS.items():
        section = section.replace(real, os.path.join(root, stand_in))
    section = section.replace("/etc/systemd/system", root)
    preamble = (
        "set -euo pipefail\n"
        "warn() { :; }\n"
        "systemctl() { :; }\n"
        "userdel() { :; }\n"
        'SERVICE_USER="sensecap"\n'
        'INSTALL_DIR="%s"\n' % os.path.join(root, "opt")
    )
    return subprocess.run(
        ["bash", "-c", preamble + section + "\n" + during_install + "\nexit 1\n"],
        capture_output=True,
        text=True,
        check=False,
    )


class InstallerRollbackTests(unittest.TestCase):
    """Rollback behaviour of every daemon installer.

    The test methods take no arguments, return None and raise AssertionError
    when a check fails.
    """

    def test_installers_are_found(self):
        """The search finds all ten installers, so the tests below run."""
        self.assertGreaterEqual(len(INSTALLERS), 10)

    def test_early_failure_keeps_existing_shared_folders(self):
        """A failure before any folder step leaves other daemons' files."""
        for installer in INSTALLERS:
            with self.subTest(installer=installer), tempfile.TemporaryDirectory() as root:
                kept = [os.path.join(root, name, "other-daemon") for name in SHARED_DIRS.values()]
                for path in kept:
                    os.makedirs(os.path.dirname(path))
                    open(path, "w").close()
                result = run_failed_install(installer, root)
                self.assertEqual(result.returncode, 1, result.stderr)
                for path in kept:
                    self.assertTrue(os.path.exists(path), "rollback deleted " + path)

    def test_failure_removes_folders_the_run_created(self):
        """On a clean host, folders made before the failure are removed."""
        for installer in INSTALLERS:
            with self.subTest(installer=installer), tempfile.TemporaryDirectory() as root:
                made = [os.path.join(root, name) for name in SHARED_DIRS.values()]
                result = run_failed_install(installer, root, "mkdir -p " + " ".join(made))
                self.assertEqual(result.returncode, 1, result.stderr)
                for path in made:
                    self.assertFalse(os.path.exists(path), "rollback left " + path)


if __name__ == "__main__":
    unittest.main()
