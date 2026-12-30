# daemons/include/tests/test_installer_rollback.py
#
# Purpose:
#   Tests the rollback that every daemon's installer/install.sh runs when an
#   install fails: the code, config, folders and systemd service that were
#   there before must come back exactly, and what the failed run made itself
#   must be removed.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
"""Rollback tests for the daemon installers.

Most tests cut the rollback section (flags, rollback() and its trap) out of
an install.sh, point its paths at a temporary directory and run it in bash.
The service tests also run the script's own systemd section, against a small
stand-in for systemctl that keeps its state in that directory.
The whole-install tests run the complete script the same way, and compare
every file before and after.
Nothing outside that directory is touched and no root access is needed.
"""

import concurrent.futures
import glob
import os
import re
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
# The first call of the verb named by $FAIL_VERB fails (for is-active, the first
# --quiet one, which is the check after starting); a failed restart leaves the
# service stopped, as systemd would. A restart also records which version of the
# code it started, from the VERSION file the whole-install tests deploy.
FAKE_SYSTEMCTL = r"""
FAIL_VERB=""
systemctl() {
    local verb="$1" state
    if [[ "$verb" == "$FAIL_VERB" && ! -e "$ROOT/has-failed" ]] &&
        [[ "$verb" != is-active || "$2" == --quiet ]]; then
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
            cat "$INSTALL_DIR/daemons/VERSION" > "$ROOT/running-code" 2>/dev/null || true
            echo active > "$ROOT/active" ;;
        stop) rm -f "$ROOT/active" ;;
    esac
}
"""

# Bash stand-ins for the other commands a whole install.sh runs that need root,
# the network or GNU tools. $FAIL_VERB can name "apt-get", "backup" (the first
# copy of the installed code) or "rsync" (part-way through deploying), and
# $RESTORE_FAILS=1 makes copying the backup back fail. chown calls are logged.
# The syntax check is skipped, since it would write into the shared source tree.
FAKE_COMMANDS = r"""
apt-get() { [[ "$FAIL_VERB" != apt-get ]]; }
id() { [[ -e "$ROOT/user-exists" ]]; }
useradd() { touch "$ROOT/user-exists"; }
userdel() { rm -f "$ROOT/user-exists"; }
sleep() { :; }
journalctl() { :; }
python3() {
    if [[ "$2" == py_compile ]]; then return 0; fi
    command python3 "$@"
}
chown() { echo "$*" >> "$ROOT/chown-log"; }
stat() {
    command stat "$@" 2>/dev/null || python3 -c 'import os, sys
s = os.stat(sys.argv[1])
print("%d:%d %o" % (s.st_uid, s.st_gid, s.st_mode & 0o7777))' "${@: -1}"
}
cp() {
    if [[ "$1" == -a && "$FAIL_VERB" == backup ]]; then return 1; fi
    if [[ "$*" == "-a "* && "$2" == *.rollback.*/code/. ]] &&
        [[ "${RESTORE_FAILS:-0}" -eq 1 ]]; then return 1; fi
    command cp "$@"
}
rsync() {
    local from="${@: -2:1}" to="${@: -1}"
    rm -rf "$to"
    mkdir -p "$to"
    if [[ "$FAIL_VERB" == rsync ]]; then echo new > "$to/VERSION"; return 1; fi
    command cp -R "$from." "$to"
}
"""

# Options an installer can't do without when it can't prompt, by the name of the
# folder above its installer/.
REQUIRED_OPTIONS = {"cwop": ["--latitude", "49.0583", "--longitude", "-72.0292"]}

# Every step at which the whole-install tests make the install fail.
INSTALL_STEPS = (
    "apt-get", "backup", "rsync", "daemon-reload", "enable", "restart", "is-active",
)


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


def required_options(installer):
    """Finds the options an installer needs when it can't prompt.

    Args:
        installer: path of an install.sh.

    Returns:
        A list of command-line arguments; empty for most installers.
    """
    daemon = os.path.basename(os.path.dirname(os.path.dirname(installer)))
    return REQUIRED_OPTIONS.get(daemon, [])


def run_whole_install(installer, root, source, fail_verb, restore_fails=False, options=None):
    """Runs a complete install.sh against a temporary directory.

    Args:
        installer: path of an install.sh.
        root: temporary directory that stands in for the filesystem; it must
            have a "systemd" folder.
        source: folder holding the daemons/ tree to deploy.
        fail_verb: the step to fail at, one of INSTALL_STEPS, or "" to succeed.
        restore_fails: True to make rollback's copy of the old code fail.
        options: more arguments for the installer; None for the ones it needs.

    Returns:
        The subprocess.CompletedProcess of the bash run.

    Raises:
        OSError: if the script can't be read or bash can't be run.
    """
    with open(installer, encoding="utf-8") as handle:
        script = handle.read()
    for real, stand_in in SHARED_DIRS.items():
        script = script.replace(real, os.path.join(root, stand_in, "sensecap-weather"))
    script = script.replace("/etc/systemd/system", os.path.join(root, "systemd"))
    script = script.replace("$EUID", "0")
    preamble = "ROOT='%s'\n" % root + FAKE_SYSTEMCTL + FAKE_COMMANDS
    preamble += "FAIL_VERB='%s'\nRESTORE_FAILS=%d\n" % (fail_verb, restore_fails)
    return subprocess.run(
        ["bash", "-c", preamble + script, "install.sh", "--non-interactive",
         "--source-dir", source]
        + (required_options(installer) if options is None else options),
        capture_output=True,
        text=True,
        check=False,
        stdin=subprocess.DEVNULL,
    )


def snapshot(root):
    """Records everything an install can change under a stand-in filesystem.

    Args:
        root: the temporary directory given to run_whole_install().

    Returns:
        A dict from each path under opt, etc, log and systemd, and the enabled,
        active and user-exists markers, to its permission bits and, for a file,
        its bytes.

    Raises:
        OSError: if a file can't be read.
    """
    found = {}
    for name in list(SHARED_DIRS.values()) + ["systemd", "enabled", "active", "user-exists"]:
        top = os.path.join(root, name)
        paths = [top] if os.path.exists(top) else []
        for folder, folders, files in os.walk(top):
            paths += [os.path.join(folder, entry) for entry in folders + files]
        for path in paths:
            content = None
            if not os.path.isdir(path):
                with open(path, "rb") as handle:
                    content = handle.read()
            found[os.path.relpath(path, root)] = (os.stat(path).st_mode & 0o7777, content)
    return found


def differences(before, after):
    """Lists what differs between two snapshots.

    Args:
        before: a snapshot() result.
        after: a later snapshot() result.

    Returns:
        A sorted list of the paths added, removed or changed; empty if none.
    """
    paths = before.keys() | after.keys()
    return sorted(path for path in paths if before.get(path) != after.get(path))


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


class WholeInstallTests(unittest.TestCase):
    """Runs every complete installer and checks what a failure leaves behind.

    The test methods take no arguments, return None and raise AssertionError
    when a check fails.
    """

    @classmethod
    def setUpClass(cls):
        """Makes the "new version" source tree that the tests deploy."""
        holder = tempfile.TemporaryDirectory()
        cls.addClassCleanup(holder.cleanup)
        cls.source = holder.name
        new = os.path.join(cls.source, "daemons")
        shutil.copytree(DAEMONS_DIR, new, ignore=shutil.ignore_patterns("__pycache__", "tests"))
        write_file(os.path.join(new, "VERSION"), "new\n")

    def make_old_version(self, installer, root, with_config=True):
        """Lays out a host with an older, running version already installed.

        Permissions differ from the ones the installer sets, so that a test
        notices if they aren't put back.

        Args:
            installer: path of the install.sh about to be run.
            root: empty temporary directory standing in for the filesystem.
            with_config: False to leave out this daemon's own config file.

        Returns:
            None.
        """
        for name in SHARED_DIRS.values():
            os.makedirs(os.path.join(root, name, "sensecap-weather"))
        os.mkdir(os.path.join(root, "systemd"))
        code = os.path.join(root, "opt", "sensecap-weather", "daemons")
        os.makedirs(os.path.join(code, "old-folder"))
        write_file(os.path.join(code, "VERSION"), "old\n")
        write_file(os.path.join(code, "old-folder", "removed-since.py"), "# old\n")
        os.chmod(os.path.join(code, "old-folder", "removed-since.py"), 0o700)
        etc = os.path.join(root, "etc", "sensecap-weather")
        write_file(os.path.join(etc, "other-daemon.ini"), "key = other\n")
        if with_config:
            config = os.path.join(etc, self.config_name(installer))
            write_file(config, "key = mine\n")
            os.chmod(config, 0o600)
        os.chmod(etc, 0o711)
        os.chmod(os.path.join(root, "log", "sensecap-weather"), 0o700)
        unit = os.path.join(root, "systemd", os.path.basename(unit_template(installer)))
        write_file(unit, OLD_UNIT)
        write_file(os.path.join(root, "enabled"), "")
        write_file(os.path.join(root, "active"), "active\n")
        write_file(os.path.join(root, "user-exists"), "")

    def config_name(self, installer):
        """Finds the name of the config file an installer writes.

        Args:
            installer: path of an install.sh.

        Returns:
            The file name, such as "poller.ini".
        """
        found = re.search(r'^CONFIG_FILE="\$CONFIG_DIR/(.+)"$', read_file(installer), re.M)
        return found.group(1)

    def check_reverts(self, with_config):
        """Fails an upgrade at every step and checks nothing at all changed.

        Args:
            with_config: whether the daemon's config file existed before.

        Returns:
            None.

        Raises:
            AssertionError: if anything differs after rollback.
        """
        def run_case(installer, verb):
            """Runs one failed upgrade; see run_whole_install().

            Returns:
                (before, after, bash result, version of the code last started).
            """
            with tempfile.TemporaryDirectory() as root:
                self.make_old_version(installer, root, with_config)
                before = snapshot(root)
                result = run_whole_install(installer, root, self.source, verb)
                started = read_file(os.path.join(root, "running-code"))
                return before, snapshot(root), result, started

        for (installer, verb), outcome in self.run_cases(run_case, INSTALL_STEPS):
            before, after, result, started = outcome
            with self.subTest(installer=installer, verb=verb):
                self.assertNotEqual(result.returncode, 0, result.stderr)
                self.assertEqual(differences(before, after), [], result.stderr)
                self.assertIn("Rollback complete", result.stderr)
                if verb in ("restart", "is-active"):
                    self.assertEqual(started, "old\n", "not restarted on the old code")

    def run_cases(self, run_case, steps):
        """Runs a function for every installer and step, several at a time.

        Each case spends its time waiting for its own bash process and has its
        own temporary directory, so they don't affect each other.

        Args:
            run_case: function taking (installer, step).
            steps: the steps to run each installer with.

        Returns:
            A list of ((installer, step), run_case's return value) pairs.
        """
        cases = [(installer, step) for installer in INSTALLERS for step in steps]
        with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
            return list(zip(cases, pool.map(lambda case: run_case(*case), cases)))

    def test_failed_upgrade_reverts_everything(self):
        """Code, config, permissions and service all match the old version."""
        self.check_reverts(with_config=True)

    def test_failed_upgrade_removes_config_it_created(self):
        """A config file the failed run made goes; other daemons' files stay."""
        self.check_reverts(with_config=False)

    def test_failed_upgrade_restores_owners(self):
        """The last owner given to each config and log path is the old one."""
        owner = "%d:%d" % (os.getuid(), os.getgid())
        for installer in INSTALLERS:
            with self.subTest(installer=installer), tempfile.TemporaryDirectory() as root:
                self.make_old_version(installer, root)
                # A new folder's group can differ from the user's own (macOS).
                for folder, _, files in os.walk(root):
                    for entry in [folder] + [os.path.join(folder, name) for name in files]:
                        os.chown(entry, os.getuid(), os.getgid())
                run_whole_install(installer, root, self.source, "is-active")
                calls = read_file(os.path.join(root, "chown-log")).splitlines()
                etc = os.path.join(root, "etc", "sensecap-weather")
                for path in (
                    etc,
                    os.path.join(etc, self.config_name(installer)),
                    os.path.join(root, "log", "sensecap-weather"),
                ):
                    last = [call for call in calls if path in call.split()][-1]
                    self.assertEqual(last.split()[0], owner, last)

    def test_failed_fresh_install_leaves_nothing(self):
        """On a clean host, a failure at any step leaves the host clean."""
        def run_case(installer, verb):
            """Runs one failed fresh install; returns (before, after, result)."""
            with tempfile.TemporaryDirectory() as root:
                for name in list(SHARED_DIRS.values()) + ["systemd"]:
                    os.mkdir(os.path.join(root, name))
                before = snapshot(root)
                result = run_whole_install(installer, root, self.source, verb)
                return before, snapshot(root), result

        # There's nothing to back up on a clean host.
        steps = [step for step in INSTALL_STEPS if step != "backup"]
        for (installer, verb), (before, after, result) in self.run_cases(run_case, steps):
            with self.subTest(installer=installer, verb=verb):
                self.assertNotEqual(result.returncode, 0, result.stderr)
                self.assertEqual(differences(before, after), [], result.stderr)

    def test_cwop_needs_a_position(self):
        """Without a prompt or a full position, CWOP's installer changes nothing."""
        (installer,) = [path for path in INSTALLERS if required_options(path)]
        for options in ([], ["--latitude", "49.0583"], ["--longitude", "-72.0292"]):
            with self.subTest(options=options), tempfile.TemporaryDirectory() as root:
                for name in list(SHARED_DIRS.values()) + ["systemd"]:
                    os.mkdir(os.path.join(root, name))
                before = snapshot(root)
                result = run_whole_install(installer, root, self.source, "", options=options)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("--latitude", result.stderr)
                self.assertEqual(differences(before, snapshot(root)), [], result.stderr)

    def test_cwop_writes_the_position_it_is_given(self):
        """A fresh install puts --latitude and --longitude in the config file."""
        (installer,) = [path for path in INSTALLERS if required_options(path)]
        with tempfile.TemporaryDirectory() as root:
            for name in list(SHARED_DIRS.values()) + ["systemd"]:
                os.mkdir(os.path.join(root, name))
            result = run_whole_install(installer, root, self.source, "")
            self.assertEqual(result.returncode, 0, result.stderr)
            written = read_file(
                os.path.join(root, "etc", "sensecap-weather", self.config_name(installer))
            )
            self.assertIn("\nlatitude = 49.0583\nlongitude = -72.0292\n", written)

    def test_cwop_upgrade_does_not_need_a_position(self):
        """An upgrade keeps the config file, so it needs no position."""
        (installer,) = [path for path in INSTALLERS if required_options(path)]
        with tempfile.TemporaryDirectory() as root:
            self.make_old_version(installer, root)
            result = run_whole_install(installer, root, self.source, "", options=[])
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_successful_upgrade_keeps_new_code_only(self):
        """A good upgrade runs the new code and leaves no backup behind."""
        for installer in INSTALLERS:
            with self.subTest(installer=installer), tempfile.TemporaryDirectory() as root:
                self.make_old_version(installer, root)
                result = run_whole_install(installer, root, self.source, "")
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(read_file(os.path.join(root, "running-code")), "new\n")
                self.assertEqual(os.listdir(os.path.join(root, "opt")), ["sensecap-weather"])

    def test_backup_is_kept_when_restoring_fails(self):
        """If the old code can't be copied back, its backup isn't deleted."""
        for installer in INSTALLERS:
            with self.subTest(installer=installer), tempfile.TemporaryDirectory() as root:
                self.make_old_version(installer, root)
                result = run_whole_install(
                    installer, root, self.source, "restart", restore_fails=True
                )
                kept = glob.glob(os.path.join(root, "opt", "*.rollback.*"))
                self.assertEqual(len(kept), 1, result.stderr)
                self.assertEqual(
                    read_file(os.path.join(kept[0], "code", "daemons", "VERSION")), "old\n"
                )
                self.assertIn(kept[0], result.stderr)
                self.assertNotIn("Rollback complete", result.stderr)


if __name__ == "__main__":
    unittest.main()
