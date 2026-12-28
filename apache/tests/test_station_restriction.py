# apache/tests/test_station_restriction.py
#
# Purpose:
#   Checks that every CGI endpoint refuses a station other than the one
#   configured in config.ini, without asking SenseCAP about it.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
"""Runs each apache/cgi-bin script as Apache would, asking for another station."""
import glob
import os
import runpy
import unittest
from unittest import mock

import testutil  # noqa: F401

import _common as common

# Every endpoint script: the cgi-bin modules that aren't "_"-prefixed helpers.
SCRIPTS = sorted(
    path for path in glob.glob(os.path.join(testutil.CGI_BIN, "*.py"))
    if not os.path.basename(path).startswith("_")
)


class StationRestrictionTests(unittest.TestCase):
    """Each endpoint answers 403 for a device_eui that isn't the configured one."""

    def test_every_endpoint_refuses_another_station(self):
        query = "device_eui=2CF7F1C0DEFA0001&range=24h&measurement_id=4097"
        self.assertTrue(SCRIPTS)
        for script in SCRIPTS:
            with self.subTest(script=os.path.basename(script)), \
                    mock.patch.dict(os.environ, {"QUERY_STRING": query}), \
                    mock.patch.object(common, "load_config", return_value=dict(testutil.FAKE_CONFIG)), \
                    mock.patch("urllib.request.urlopen", side_effect=OSError("no network in tests")) as urlopen:
                raw = testutil.run_capturing_stdout(lambda: runpy.run_path(script, run_name="__main__"))
                status, _, _ = testutil.split_response(raw)
                self.assertEqual(status, "Status: 403 Forbidden")
                urlopen.assert_not_called()


if __name__ == "__main__":
    unittest.main()
