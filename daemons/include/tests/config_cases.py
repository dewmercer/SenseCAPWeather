# daemons/include/tests/config_cases.py
#
# Purpose:
#   Test cases every daemon's config loading must pass: % in a secret, and
#   config files that are broken in ways that used to crash the daemon.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
"""Shared bad-config test cases, mixed into each daemon's test_config.py.

Every daemon must read a ``%`` in a password or key literally, and must
answer a broken config file with one clear ERROR line and exit status 1,
never a traceback and never the text of the secret. Each daemon's own
``test_config.py`` subclasses :class:`BadConfigCases` together with
``unittest.TestCase`` and fills in the class attributes.
"""
import os
import tempfile
from unittest import mock

#: A secret with a distinctive prefix, to search messages and logs for.
SECRET = "S3cretValue"


class BadConfigCases:
    """Config-file cases common to all daemons; mix into a unittest.TestCase."""

    #: The daemon's imported ``config`` module.
    config_module = None
    #: The daemon's imported main module (``poller``, ``publisher`` or ``notifier``).
    main_module = None
    #: The ``<NAME>`` in the daemon's ``SENSECAP_<NAME>_CONFIG`` variables.
    env_name = ""
    #: A complete, valid .ini file. ``@SECRET@`` stands for the password or
    #: key, ``@HOST@`` for the server's URL or host name.
    valid_ini = ""
    #: A valid value for ``@HOST@``.
    good_host = "https://example.test/api"
    #: Values for ``@HOST@`` the daemon could never connect to.
    bad_hosts = ("example.test/api", "https://", "https://[bad/", "https://example.test:port/", "https://a b/")
    #: The key of ``load_config()``'s result that holds the secret.
    secret_key = ""
    #: What ``a%%b`` is read as: "a%b" where the config used to need %
    #: doubled, so files written that way keep working.
    doubled_percent_result = "a%b"

    def _ini(self, secret=SECRET, host=None):
        """Fills in :attr:`valid_ini`.

        Args:
            secret (str): The password or key.
            host (str | None): The server; None = :attr:`good_host`.

        Returns:
            str: The .ini text.
        """
        return self.valid_ini.replace("@SECRET@", secret).replace("@HOST@", host or self.good_host)

    def _write_bytes(self, contents):
        """Writes a config file to a fresh temporary directory.

        Args:
            contents (bytes): The file's exact contents.

        Returns:
            str: Path of the file, removed when the test ends.
        """
        tmpdir = tempfile.TemporaryDirectory()
        self.addCleanup(tmpdir.cleanup)
        path = os.path.join(tmpdir.name, "daemon.ini")
        with open(path, "wb") as handle:
            handle.write(contents)
        return path

    def _broken_files(self):
        """The broken config files, each with the secret on or near the bad line.

        Returns:
            dict[str, bytes]: What's wrong -> file contents.
        """
        valid = self._ini()
        return {
            "text before the first section": f"{SECRET}\n{valid}".encode(),
            "line without =": f"{valid}{SECRET}\n".encode(),
            "repeated key": f"{valid}again = {SECRET}\nagain = {SECRET}\n".encode(),
            "repeated section": f"{valid}[twice]\n[twice]\n".encode(),
            "not UTF-8": valid.encode() + b"note = \xff\xfe\n",
        }

    def test_percent_in_secret_is_read_literally(self):
        """A % anywhere in the secret must be read as typed, not as interpolation syntax."""
        for secret in ("50%off", "100%", "%(x)s", "a%%b%c"):
            with self.subTest(secret=secret):
                cfg = self.config_module.load_config(self._write_bytes(self._ini(secret=secret).encode()))
                self.assertEqual(cfg[self.secret_key], secret)

    def test_doubled_percent_keeps_its_existing_meaning(self):
        """A config file that already doubles its % must load exactly as it did before."""
        cfg = self.config_module.load_config(self._write_bytes(self._ini(secret="a%%b").encode()))
        self.assertEqual(cfg[self.secret_key], self.doubled_percent_result)

    def test_broken_file_raises_config_error_without_the_secret(self):
        """Every kind of broken file must raise ConfigError naming the file, without quoting its text."""
        for problem, contents in self._broken_files().items():
            with self.subTest(problem=problem):
                path = self._write_bytes(contents)
                with self.assertRaises(self.config_module.ConfigError) as ctx:
                    self.config_module.load_config(path)
                self.assertIn(path, str(ctx.exception))
                self.assertNotIn(SECRET, str(ctx.exception))

    def test_unusable_host_raises_config_error(self):
        """A server that isn't a usable URL or host name must be refused at startup."""
        for host in self.bad_hosts:
            with self.subTest(host=host):
                path = self._write_bytes(self._ini(host=host).encode())
                with self.assertRaises(self.config_module.ConfigError) as ctx:
                    self.config_module.load_config(path)
                self.assertNotIn(SECRET, str(ctx.exception))

    def test_main_logs_a_broken_file_and_exits_1(self):
        """main() must log a broken config as an ERROR and return 1, with the secret in neither log nor status."""
        path = self._write_bytes(self._broken_files()["line without ="])
        directory = os.path.dirname(path)
        prefix = f"SENSECAP_{self.env_name}"
        env = {f"{prefix}_CONFIG": path, f"{prefix}_LOG_DIR": directory, f"{prefix}_STATUS_DIR": directory}
        with mock.patch.dict(os.environ, env):
            self.assertEqual(self.main_module.main(["--once"]), 1)
        written = ""
        for name in os.listdir(directory):
            if name != "daemon.ini":
                with open(os.path.join(directory, name), encoding="utf-8") as handle:
                    written += handle.read()
        self.assertIn("ERROR: ", written)
        self.assertNotIn(SECRET, written)
