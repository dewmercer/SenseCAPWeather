# daemons/include/tests/test_installer_rollback.py
#
# Purpose:
#   Tests the rollback that every daemon's installer/install.sh runs when an
#   install fails: folders and systemd services that were there before must
#   survive, and those the failed run made itself must be removed.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
"""Rollback tests for the daemon installers.

Each test cuts the rollback section (flags, rollback() and its trap) out of
an install.sh, points its paths at a temporary directory and runs it in bash.
The service tests also run the script's own systemd section, against a small
stand-in for systemctl that keeps its state in that directory.
Nothing outside that directory is touched and no root access is needed.
"""

import glob
import os
import shutil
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

# The unit file text that stands for the version installed before an upgrade.
OLD_UNIT = "[Service]\nExecStart=/old/version\n"

# Bash stand-in for systemctl. State lives in $ROOT: "enabled" exists while the
# service is enabled, "active" holds its is-active state while that isn't
# "inactive", and "running-unit" is the unit file it was last started from.
# The first call of the verb named by $FAIL_VERB fails; a failed restart leaves
# the service stopped, as systemd would.
FAKE_SYSTEMCTL = r"""
FAIL_VERB=""
systemctl() {
    local verb="$1" state
    if [[ "$verb" == "$FAIL_VERB" && ! -e "$ROOT/has-failed" ]]; then
        touch "$ROOT/has-failed"
        [[ "$verb" == restart ]] && rm -f "$ROOT/active"
        return 1
    fi
    case "$verb" in
        is-enabled) [[ -e "$ROOT/enabled" ]] ;;
        is-active)
            state="$(cat "$ROOT/active" 2>/dev/null || echo inactive)"
            [[ "$2" == --quiet ]] || echo "$state"
            [[ "$state" == active ]] ;;
        enable) touch "$ROOT/enabled" ;;
        disable)
            rm -f "$ROOT/enabled"
            if [[ "$2" == --now ]]; then rm -f "$ROOT/active"; fi ;;
        restart)
            cp "$SERVICE_UNIT_PATH" "$ROOT/running-unit"
            echo active > "$ROOT/active" ;;
        stop) rm -f "$ROOT/active" ;;
    esac
}
"""


def read_file(path):
    """Reads a text file.

    Args:
        path: path of the file.

    Returns:
        The file's text, or None if it doesn't exist.

    Raises:
        OSError: if the file exists but can't be read.
    """
    if not os.path.exists(path):
        return None
    with open(path, encoding="utf-8") as handle:
        return handle.read()


def write_file(path, text):
    """Writes a text file, replacing what was there.

    Args:
        path: path of the file; its folder must exist.
        text: the new contents.

    Returns:
        None.

    Raises:
        OSError: if the file can't be written.
    """
    with open(path, "w", encoding="utf-8") as handle:
        handle.write(text)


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
        "log() { :; }\n"
        "die() { exit 1; }\n"
        "sleep() { :; }\n"
        "journalctl() { :; }\n"
        "userdel() { :; }\n"
        "ROOT='%s'\n" % root
        + FAKE_SYSTEMCTL
        +
        'SERVICE_USER="sensecap"\n'
        'INSTALL_DIR="%s"\n' % os.path.join(root, "opt")
    )
    return subprocess.run(
        ["bash", "-c", preamble + section + "\n" + during_install + "\nexit 1\n"],
        capture_output=True,
        text=True,
        check=False,
    )


def run_failed_service_step(installer, root, fail_verb):
    """Runs an installer's rollback and systemd sections, failing in the latter.

    Args:
        installer: path of an install.sh.
        root: temporary directory that stands in for the filesystem. It gets
            the daemon's unit template, unless fail_verb is "sed".
        fail_verb: the systemctl verb whose first call fails, or "sed" to fail
            while the unit file is being written (its template is missing).

    Returns:
        The subprocess.CompletedProcess of the bash run (exit status not 0).

    Raises:
        ValueError: if the script's systemd section can't be found.
        OSError: if a file can't be read or written or bash can't be run.
    """
    with open(installer, encoding="utf-8") as handle:
        script = handle.read()
    start = script.index('\nlog "Installing sensecap-')
    end = script.index("\nINSTALL_SUCCEEDED=1", start)
    if fail_verb != "sed":
        folder = os.path.dirname(installer)
        deployed = os.path.join(root, "opt", os.path.relpath(folder, os.path.dirname(DAEMONS_DIR)))
        os.makedirs(deployed)
        shutil.copy(unit_template(installer), deployed)
    return run_failed_install(
        installer, root, "FAIL_VERB='%s'\n" % fail_verb + script[start:end]
    )


def unit_template(installer):
    """Finds the unit file template beside an installer.

    Args:
        installer: path of an install.sh.

    Returns:
        The path of the one .service file in the same folder.

    Raises:
        ValueError: if there isn't exactly one.
    """
    (template,) = glob.glob(os.path.join(os.path.dirname(installer), "*.service"))
    return template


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

    def check_upgrade(self, enabled, active, fail_verbs):
        """Fails an upgrade at each given step and checks the service is as before.

        Args:
            enabled: True if the service was enabled before the upgrade.
            active: its is-active state before the upgrade: "active",
                "activating" (waiting to be restarted) or None if stopped.
            fail_verbs: the steps to fail at; see run_failed_service_step().

        Returns:
            None.

        Raises:
            AssertionError: if rollback didn't restore the service.
        """
        for installer in INSTALLERS:
            for verb in fail_verbs:
                with self.subTest(
                    installer=installer, verb=verb
                ), tempfile.TemporaryDirectory() as root:
                    unit = os.path.join(root, os.path.basename(unit_template(installer)))
                    write_file(unit, OLD_UNIT)
                    write_file(os.path.join(root, "running-unit"), OLD_UNIT)
                    if enabled:
                        write_file(os.path.join(root, "enabled"), "")
                    if active:
                        write_file(os.path.join(root, "active"), active + "\n")
                    result = run_failed_service_step(installer, root, verb)
                    self.assertNotEqual(result.returncode, 0, result.stderr)
                    self.assertEqual(read_file(unit), OLD_UNIT, "unit file not restored")
                    self.assertEqual(os.path.exists(os.path.join(root, "enabled")), enabled)
                    self.assertEqual(
                        os.path.exists(os.path.join(root, "active")), active is not None
                    )
                    if active:
                        self.assertEqual(
                            read_file(os.path.join(root, "running-unit")),
                            OLD_UNIT,
                            "service left running from the failed upgrade's unit file",
                        )

    def test_failed_upgrade_keeps_running_service(self):
        """An enabled, running service survives a failure at any step."""
        self.check_upgrade(
            True, "active", ["sed", "daemon-reload", "enable", "restart", "is-active"]
        )

    def test_failed_upgrade_keeps_service_awaiting_restart(self):
        """A service systemd was about to restart is started, not stopped."""
        self.check_upgrade(True, "activating", ["restart", "is-active"])

    def test_failed_upgrade_keeps_stopped_service_stopped(self):
        """A service that was disabled and stopped is left that way."""
        self.check_upgrade(False, None, ["enable", "restart", "is-active"])

    def test_failed_upgrade_keeps_disabled_running_service(self):
        """A service started by hand keeps running and stays disabled."""
        self.check_upgrade(False, "active", ["restart", "is-active"])

    def test_failed_upgrade_leaves_running_process_alone(self):
        """A failure before the restart step doesn't restart the service.

        The running process still has the old code loaded, so restarting it
        would only interrupt it.
        """
        for installer in INSTALLERS:
            with self.subTest(installer=installer), tempfile.TemporaryDirectory() as root:
                unit = os.path.join(root, os.path.basename(unit_template(installer)))
                write_file(unit, OLD_UNIT)
                write_file(os.path.join(root, "enabled"), "")
                write_file(os.path.join(root, "active"), "active\n")
                run_failed_service_step(installer, root, "enable")
                self.assertTrue(os.path.exists(os.path.join(root, "active")), "service stopped")
                self.assertIsNone(
                    read_file(os.path.join(root, "running-unit")), "service was restarted"
                )

    def test_failed_fresh_install_removes_service(self):
        """On a host without the daemon, a failure leaves no service behind."""
        for installer in INSTALLERS:
            for verb in ("sed", "daemon-reload", "enable", "restart", "is-active"):
                with self.subTest(
                    installer=installer, verb=verb
                ), tempfile.TemporaryDirectory() as root:
                    result = run_failed_service_step(installer, root, verb)
                    self.assertNotEqual(result.returncode, 0, result.stderr)
                    for name in (os.path.basename(unit_template(installer)), "enabled", "active"):
                        self.assertFalse(
                            os.path.exists(os.path.join(root, name)), "rollback left " + name
                        )


if __name__ == "__main__":
    unittest.main()
