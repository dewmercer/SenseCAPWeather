# apache/tests/test_wind_rose.py
#
# Purpose:
#   Tests for the wind_rose endpoint and _wind_rose.fetch_wind_rose.
#   Test methods take no arguments and return None; each raises AssertionError
#   when an expectation is not met.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
"""Tests for apache/cgi-bin/wind_rose.py and `_wind_rose.fetch_wind_rose`.

Covers a successful 7-day fetch (both measurements requested over the right
window with the range's limit, rendered as the rose body), an unknown
range, and an upstream SenseCAP error.
"""
import json
import os
import unittest
import urllib.parse
from unittest import mock

import testutil  # noqa: F401

import _common as common
import _wind_rose
import wind_rose as endpoint


def _payload(measurement_id, points):
    """A list_telemetry_data body for one measurement's (iso_time, value) points.

    Args:
        measurement_id: SenseCAP measurement ID string.
        points: (ISO-8601 time, value) pairs.

    Returns:
        The JSON body bytes.
    """
    return json.dumps({"code": "0", "data": {"list": [
        [[1, measurement_id]], [[[value, iso] for iso, value in points]],
    ]}}).encode()


class FetchWindRoseTests(unittest.TestCase):
    """`_wind_rose.fetch_wind_rose` against a stubbed SenseCAP."""

    def test_requests_both_measurements_over_the_range(self):
        """7d asks for 4104 then 4105 across 7 days with a 3000 limit, and pairs them."""
        requests = []

        def fake(endpoint_name, query, config):
            """Record the query and return one reading for its measurement.

            Args:
                endpoint_name: ignored.
                query: the request's query dict.
                config: ignored.

            Returns:
                (200, body bytes).
            """
            requests.append(query)
            mid = query["measurement_id"]
            value = 90 if mid == "4104" else 5.0
            return 200, _payload(mid, [("2026-11-20T10:00:00.000Z", value)])

        with mock.patch.object(common, "fetch_sensecap", side_effect=fake):
            rose = _wind_rose.fetch_wind_rose({}, "EUI", "7d", now_ms=1_800_000_000_000)
        self.assertEqual([q["measurement_id"] for q in requests], ["4104", "4105"])
        self.assertEqual(int(requests[0]["time_end"]) - int(requests[0]["time_start"]), 7 * 86400 * 1000)
        self.assertEqual(requests[0]["limit"], "3000")
        self.assertEqual(rose["total"], 1)
        self.assertEqual(sum(rose["sectors"][4]), 1)

    def test_thirty_days_covers_a_month_of_readings(self):
        """30d's limit fits ~8,640 five-minute readings."""
        span_ms, limit = _wind_rose.RANGES["30d"]
        self.assertGreaterEqual(limit, span_ms // (5 * 60 * 1000))

    def test_unknown_range(self):
        """An unknown range is a 400."""
        with self.assertRaises(common.ApiError) as ctx:
            _wind_rose.fetch_wind_rose({}, "EUI", "1y")
        self.assertEqual(ctx.exception.status, 400)


class MainTests(unittest.TestCase):
    """wind_rose.main() end to end."""

    def _run(self, query, fetch):
        """Runs main() with `fetch` standing in for SenseCAP; returns (status line, body).

        Args:
            query: dict of query-string parameters.
            fetch: replacement for common.fetch_sensecap.

        Returns:
            (status line, body text).
        """
        with mock.patch.object(common, "load_config", return_value=dict(testutil.FAKE_CONFIG)), \
             mock.patch.object(common, "fetch_sensecap", side_effect=fetch), \
             mock.patch.dict(os.environ, {"QUERY_STRING": urllib.parse.urlencode(query)}):
            raw = testutil.run_capturing_stdout(endpoint.main)
        status_line, _, body = testutil.split_response(raw)
        return status_line, body.decode()

    def test_returns_rose_body(self):
        """A good range returns the SVG and summary as HTML."""
        def fake(name, query, config):
            """Return one southerly reading for the requested measurement.

            Args:
                name: ignored.
                query: the request's query dict.
                config: ignored.

            Returns:
                (200, body bytes).
            """
            mid = query["measurement_id"]
            return 200, _payload(mid, [("2026-11-20T10:00:00.000Z", 180 if mid == "4104" else 3.0)])
        status, body = self._run({"device_eui": testutil.FAKE_CONFIG["device_eui"], "range": "30d"}, fake)
        self.assertEqual(status, "Status: 200 OK")
        self.assertIn("<svg", body)
        self.assertIn("Mostly from S", body)

    def test_no_readings_names_the_range(self):
        """An empty range says which range had no readings."""
        status, body = self._run({"device_eui": testutil.FAKE_CONFIG["device_eui"], "range": "7d"},
                                 lambda name, query, config: (200, _payload(query["measurement_id"], [])))
        self.assertEqual(status, "Status: 200 OK")
        self.assertIn("No wind readings in the last 7 days", body)

    def test_bad_range_and_upstream_error(self):
        """400 for a bad range; 502 when SenseCAP returns an error code."""
        status, _ = self._run({"device_eui": testutil.FAKE_CONFIG["device_eui"], "range": "1y"}, lambda *a: (200, b""))
        self.assertEqual(status, "Status: 400 Bad Request")
        status, body = self._run({"device_eui": testutil.FAKE_CONFIG["device_eui"], "range": "7d"},
                                 lambda *a: (200, json.dumps({"code": "11", "msg": "nope"}).encode()))
        self.assertEqual(status, "Status: 502 Bad Gateway")
        self.assertIn("nope", body)


if __name__ == "__main__":
    unittest.main()
