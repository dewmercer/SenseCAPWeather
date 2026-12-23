#!/usr/bin/env python3
# daemons/publishers/windy/src/config.py
#
# Purpose:
#   Loads and validates the Windy publisher's .ini file: defaults, limits,
#   ConfigError and load_config().
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
"""Configuration loading for the SenseCAP Windy Publisher.

Mirrors ``daemons/publishers/weather_underground/src/config.py`` (same
``configparser``-based ``.ini`` file, same "raise a single ``ConfigError``
for any problem" approach), but carries Windy station credentials —
a Station ID and the station *password* Windy generates for it — instead
of Weather Underground's ID/key.

Config file location: by default, ``/etc/sensecap-weather/windy_publisher.ini``
— the same shared ``/etc/sensecap-weather`` config root every other daemon's
``.ini`` lives in, just a different file within it. Override the path with
the ``SENSECAP_WINDY_PUBLISHER_CONFIG`` environment variable, same purpose
as the poller's ``SENSECAP_POLLER_CONFIG``.
"""
import os

import daemon_config
from daemon_config import ConfigError

#: Default location of this daemon's config file once installed. See the
#: module docstring above for how it gets there and how to override it.
DEFAULT_CONFIG_PATH = "/etc/sensecap-weather/windy_publisher.ini"

#: Windy's observation-upload endpoint (Stations API v2,
#: ``GET /api/v2/observation/update`` — see https://stations.windy.com/api-reference),
#: used when windy_publisher.ini doesn't override it.
DEFAULT_HOST = "https://stations.windy.com/api/v2/observation/update"

#: How often, in seconds, to check ``/var/tmp/SenseCAP.data`` for a reading
#: newer than the last one published, when windy_publisher.ini doesn't
#: override it.
DEFAULT_CHECK_INTERVAL_SECONDS = 60

#: Floor under ``check_interval_seconds`` — a sanity floor against a
#: fat-fingered config value turning into a tight busy loop (a check is just
#: a local file read). Windy's own "at most once every 5 minutes" upload
#: limit is enforced separately, by ``publisher.py``'s ``RateLimit``, not by
#: this floor.
MIN_CHECK_INTERVAL_SECONDS = 10


def config_path():
    """Returns the config file path to use for this process.

    Returns:
        str: The value of the ``SENSECAP_WINDY_PUBLISHER_CONFIG`` environment
        variable if set, otherwise :data:`DEFAULT_CONFIG_PATH`.
    """
    return os.environ.get("SENSECAP_WINDY_PUBLISHER_CONFIG") or DEFAULT_CONFIG_PATH


def load_config(path=None):
    """Loads, validates, and returns this daemon's configuration.

    Args:
        path (str | None): Config file path to read. Defaults to
            :func:`config_path` when not given.

    Returns:
        dict: With keys:
            ``host`` (str): Windy observation-upload endpoint URL.
            ``station_id`` (str): Windy station ID.
            ``station_password`` (str): The station's Windy-generated
                password, sent as a Bearer token.
            ``check_interval_seconds`` (int): Requested check interval,
                already validated to be >=
                :data:`MIN_CHECK_INTERVAL_SECONDS`.

    Raises:
        ConfigError: If the file is missing or broken, lacks a required section/
            key, or specifies a check interval below the allowed minimum.
    """
    resolved_path = path or config_path()

    parser = daemon_config.read_ini(
        resolved_path,
        "Run the installer "
        "(daemons/publishers/windy/installer/install.sh), or "
        "copy daemons/publishers/windy/installer/config.ini.example "
        "there by hand and fill in your Windy station credentials."
    )

    if "windy" not in parser:
        raise ConfigError(f"{resolved_path} is missing the [windy] section")
    if "publisher" not in parser:
        raise ConfigError(f"{resolved_path} is missing the [publisher] section")

    windy = parser["windy"]
    publisher = parser["publisher"]

    try:
        result = {
            "host": daemon_config.require_http_url(windy.get("host", DEFAULT_HOST), "host", resolved_path),
            "station_id": windy["station_id"],
            "station_password": daemon_config.require_encodable(
                windy["station_password"], "station_password", resolved_path, "latin-1"
            ),
        }
    except KeyError as exc:
        raise ConfigError(f"{resolved_path} is missing required key: {exc}") from exc

    interval_raw = publisher.get("check_interval_seconds", str(DEFAULT_CHECK_INTERVAL_SECONDS))
    try:
        interval_seconds = int(interval_raw)
    except ValueError as exc:
        raise ConfigError(
            f"{resolved_path}: check_interval_seconds must be an integer, got {interval_raw!r}"
        ) from exc

    if interval_seconds < MIN_CHECK_INTERVAL_SECONDS:
        raise ConfigError(
            f"{resolved_path}: check_interval_seconds ({interval_seconds}) is below the "
            f"minimum of {MIN_CHECK_INTERVAL_SECONDS} seconds"
        )

    result["check_interval_seconds"] = interval_seconds
    return result
