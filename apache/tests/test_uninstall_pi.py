# apache/tests/test_uninstall_pi.py
#
# Purpose:
#   Runs scripts/uninstall_pi.sh against a temporary directory and checks what
#   it says about, and does with, the saved weather records.
#   Test methods take no arguments and return None; each raises AssertionError
#   when an expectation is not met.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
"""Tests for apache/scripts/uninstall_pi.sh.

The records in apache/data/ outlast SenseCAP's own ~3 months of history, so
uninstalling must name them before deleting them and must be able to keep a
copy. The script runs with stand-ins for the commands that need root or a
Debian host; nothing outside the temporary directory is touched.
"""
import os
import subprocess
import tempfile
import unittest

# The script under test.
SCRIPT = os.path.join(
    os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "scripts", "uninstall_pi.sh"
)

# Bash stand-ins for the commands the script needs that change the host.
FAKE_COMMANDS = """
apt-get() { :; }
a2disconf() { :; }
a2dismod() { :; }
apache2ctl() { :; }
systemctl() { :; }
ufw() { :; }
"""


class UninstallTests(unittest.TestCase):
    """What happens to the weather records on uninstall."""

    def setUp(self):
        """Lay out an install with one saved record in a temporary directory."""
        holder = tempfile.TemporaryDirectory()
        self.addCleanup(holder.cleanup)
        self.root = holder.name
        self.install = os.path.join(self.root, "weatherstation")
        for folder in ("cgi-bin", "config", "data"):
            os.makedirs(os.path.join(self.install, "apache", folder))
        with open(os.path.join(self.install, "apache", "data", "records.json"), "w", encoding="utf-8") as handle:
            handle.write('{"day": 1}')

    def run_script(self, *options, answer=""):
        """Run the uninstaller on the temporary install.

        Args:
            *options: more command-line arguments.
            answer: text typed at the confirmation prompt.

        Returns:
            The subprocess.CompletedProcess of the bash run.
        """
        with open(SCRIPT, encoding="utf-8") as handle:
            script = handle.read()
        script = script.replace("$EUID", "0").replace("/etc/apache2", os.path.join(self.root, "apache2"))
        return subprocess.run(
            ["bash", "-c", FAKE_COMMANDS + script, "uninstall_pi.sh", "--install-dir", self.install, *options],
            input=answer, capture_output=True, text=True, check=False,
        )

    def test_names_the_records_before_asking(self):
        """The summary shown before the prompt must mention the records, and "n" must keep them."""
        result = self.run_script(answer="n\n")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("weather records", result.stdout)
        self.assertIn("--keep-records", result.stdout)
        self.assertTrue(os.path.exists(os.path.join(self.install, "apache", "data", "records.json")))

    def test_keep_records_saves_a_copy(self):
        """--keep-records must copy the records out before the install directory goes."""
        kept = os.path.join(self.root, "kept", "records")
        result = self.run_script("--keep-records", kept, "-y")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertFalse(os.path.exists(self.install))
        with open(os.path.join(kept, "records.json"), encoding="utf-8") as handle:
            self.assertEqual(handle.read(), '{"day": 1}')

    def test_failed_copy_deletes_nothing(self):
        """If the records can't be copied, the install must be left alone."""
        blocker = os.path.join(self.root, "file")
        with open(blocker, "w", encoding="utf-8"):
            pass
        result = self.run_script("--keep-records", os.path.join(blocker, "records"), "-y")
        self.assertNotEqual(result.returncode, 0)
        self.assertTrue(os.path.exists(os.path.join(self.install, "apache", "data", "records.json")))

    def test_refuses_to_keep_records_inside_the_install(self):
        """A copy inside the directory being deleted would be lost, so it must be refused."""
        result = self.run_script("--keep-records", os.path.join(self.install, "kept"), "-y")
        self.assertNotEqual(result.returncode, 0)
        self.assertTrue(os.path.exists(self.install))

    def test_uninstalls_without_records(self):
        """An install that never saved any records must uninstall without mentioning them."""
        os.remove(os.path.join(self.install, "apache", "data", "records.json"))
        result = self.run_script("-y")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertNotIn("weather records", result.stdout)
        self.assertFalse(os.path.exists(self.install))


if __name__ == "__main__":
    unittest.main()
