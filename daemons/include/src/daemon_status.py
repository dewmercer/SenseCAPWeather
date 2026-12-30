#!/usr/bin/env python3
# daemons/include/src/daemon_status.py
#
# Purpose:
#   Shared status reporting for every daemon: StatusTracker persists a
#   daemon's counters and last error to JSON, and
#   load_status()/format_report() read and render it.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
"""Shared status-reporting helper for all SenseCAP Weather daemons.

Implements the "Status Reporting" section of ``daemons/REQUIREMENTS.md``:
every daemon must be able to report its version, when it was last started, the date/
time and details of its last error, and counts/timing of HTTP requests it
has made (total handled, succeeded, failed, and time since the last
success/failure).

The approach taken here is deliberately simple: :class:`StatusTracker`
persists a small JSON document to disk after every state change, and a
completely separate, short-lived process (e.g. the ``*-status`` control
script) can read that same file back with :func:`load_status` and render
it, *without* needing to talk to the running daemon over any kind of RPC
channel. This keeps "report status" working even if the daemon process is
itself wedged or not running (in which case the report simply shows a
stale "last started"/"last success" time, which is itself useful
diagnostic information).

Two things are exported:
    * :class:`StatusTracker` — used by a running daemon to record events.
    * :func:`format_report` — used by a status-reporting script to turn
      the persisted JSON (loaded with :meth:`StatusTracker.load`) into a
      human-readable multi-line string.
"""
import datetime
import json
import os
import tempfile

import daemon_version


def _now_iso():
    """Returns the current local time as an ISO-8601 string with offset.

    Local time (rather than UTC) is used throughout this module so that
    the persisted timestamps read naturally next to the daemon's log file,
    which (per daemons/REQUIREMENTS.md) is also timestamped in local time.

    Returns:
        str: e.g. ``"2026-12-08T14:00:00-08:00"``, to whole seconds.
    """
    return datetime.datetime.now().astimezone().isoformat(timespec="seconds")


def _parse_iso(value):
    """Parses a value previously produced by :func:`_now_iso`, or None.

    Args:
        value (str | None): An ISO-8601 timestamp string, or ``None``.

    Returns:
        datetime.datetime | None: The parsed, timezone-aware datetime, or
        ``None`` if ``value`` is ``None`` or unparsable (the latter is
        treated as "unknown" rather than raising, since a hand-edited or
        corrupted status file should degrade to "no data" rather than
        crash the status script).

    Raises:
        TypeError: If ``value`` is truthy but not a string.
    """
    if not value:
        return None
    try:
        return datetime.datetime.fromisoformat(value)
    except ValueError:
        return None


class StatusTracker:
    """Tracks and persists one daemon's operational status to a JSON file.

    A daemon process creates one instance at startup, calls
    :meth:`record_start` once, and then calls :meth:`record_request_result`
    after every outbound HTTP request it makes (or :meth:`record_error` for
    a system-level error that isn't tied to a specific HTTP request, such
    as a config-file parse failure). Each call persists the full state
    immediately, so the on-disk file is always up to date for an external
    status script to read.

    Instance attributes:
        daemon_name (str): Identifies the daemon; used to derive the
            status file's name.
        status_path (str): Full path to the JSON status file, i.e.
            ``<status_dir>/<daemon_name>.status.json``.
        state (dict): The in-memory mirror of the persisted JSON document.
            See :meth:`_default_state` for its shape.
    """

    def __init__(self, daemon_name, status_dir="/var/tmp"):
        """Create a tracker, loading any pre-existing state from disk.

        Args:
            daemon_name (str): Identifies the daemon; used to derive the
                status file's name (e.g. ``"sensecap-poller"`` ->
                ``sensecap-poller.status.json``).
            status_dir (str): Directory the status file lives in. Created
                if missing. Defaults to ``/var/tmp``, matching the
                well-known location the poller daemon also writes its
                output data file to.

        Raises:
            OSError: If ``status_dir`` cannot be created.
        """
        self.daemon_name = daemon_name
        self.status_path = os.path.join(status_dir, f"{daemon_name}.status.json")
        os.makedirs(status_dir, exist_ok=True)

        existing = load_status(self.status_path)
        self.state = existing if existing is not None else self._default_state()

    @staticmethod
    def _default_state():
        """Returns a fresh state dict with every field explicitly unset.

        Returns:
            dict: Keys are documented inline; all timestamp fields are
            ISO-8601 strings (see :func:`_now_iso`) or ``None`` when the
            corresponding event has never happened.
        """
        return {
            "version": None,  # The version running when it last started up.
            "last_started": None,  # When the daemon process last started up.
            "last_error_time": None,  # When the most recent error (of any kind) occurred.
            "last_error_detail": None,  # Human-readable detail for that error.
            "requests_total": 0,  # Count of HTTP requests attempted.
            "requests_succeeded": 0,  # Count of those that succeeded.
            "requests_failed": 0,  # Count of those that failed.
            "last_success_time": None,  # When the most recent successful request completed.
            "last_failure_time": None,  # When the most recent failed request completed.
        }

    def record_start(self):
        """Records that the daemon process has just started up, and its version.

        Should be called exactly once, early in the daemon's main entry
        point, before entering its poll loop.

        Raises:
            OSError: If the status file cannot be written.
        """
        self.state["version"] = daemon_version.VERSION
        self.state["last_started"] = _now_iso()
        self._save()

    def record_request_result(self, success, error_detail=None):
        """Records the outcome of one outbound HTTP request.

        Args:
            success (bool): Whether the request succeeded. What "success"
                means is up to the caller (typically: got an HTTP 2xx
                response with a parseable body) — this module only counts
                and timestamps, it doesn't judge.
            error_detail (str | None): When ``success`` is False, a short
                human-readable description of what went wrong (e.g.
                ``"HTTP 502: Bad Gateway"`` or an exception message). Also
                updates ``last_error_time``/``last_error_detail`` — the
                general "last error" fields are not exclusively about
                system errors, they surface the most recent problem of
                *any* kind, request failures included. Ignored when
                ``success`` is True.

        Raises:
            OSError: If the status file cannot be written.
            KeyError: If the state loaded from disk lacks a request counter.
        """
        self.state["requests_total"] += 1
        now = _now_iso()
        if success:
            self.state["requests_succeeded"] += 1
            self.state["last_success_time"] = now
        else:
            self.state["requests_failed"] += 1
            self.state["last_failure_time"] = now
            self.state["last_error_time"] = now
            self.state["last_error_detail"] = error_detail
        self._save()

    def record_error(self, detail):
        """Records a system-level error not tied to a specific HTTP request.

        Examples: a malformed config file, an unwritable output path, an
        uncaught exception in the poll loop. Does not affect the HTTP
        request counters.

        Args:
            detail (str): Human-readable description of the error.

        Raises:
            OSError: If the status file cannot be written.
        """
        self.state["last_error_time"] = _now_iso()
        self.state["last_error_detail"] = detail
        self._save()

    def _save(self):
        """Atomically writes ``self.state`` to ``self.status_path``.

        Writes to a temporary file in the same directory and then
        ``os.replace``s it over the real path, so a concurrently-running
        status-reporting script never observes a partially-written file
        (a plain ``open(..., "w")`` could be read mid-write).

        Raises:
            OSError: If the temporary file cannot be created, written or moved
                into place.
            TypeError: If ``self.state`` holds a value JSON cannot encode.
        """
        directory = os.path.dirname(self.status_path)
        fd, tmp_path = tempfile.mkstemp(dir=directory, prefix=".status-", suffix=".tmp")
        try:
            with os.fdopen(fd, "w", encoding="utf-8") as handle:
                json.dump(self.state, handle, indent=2, sort_keys=True)
                handle.write("\n")
            os.replace(tmp_path, self.status_path)
        except BaseException:
            try:
                os.remove(tmp_path)
            except OSError:
                pass
            raise
        # Status files are read by unprivileged status-reporting scripts
        # that may run as a different user than the daemon itself.
        try:
            os.chmod(self.status_path, 0o644)
        except OSError:
            pass


def load_status(status_path):
    """Reads and parses a status JSON file written by :class:`StatusTracker`.

    This is a free function (rather than a method) so a status-reporting
    script can use it without constructing a full :class:`StatusTracker`
    (which would immediately re-persist a possibly-freshly-defaulted state,
    which a read-only reporting script has no business doing).

    Args:
        status_path (str): Path to the ``.status.json`` file to read.

    Returns:
        dict | None: The parsed state dict, or ``None`` if the file
        doesn't exist yet (a daemon that has never run) or is unreadable/
        corrupt (treated the same as "no data yet" rather than raising).
    """
    try:
        with open(status_path, encoding="utf-8") as handle:
            return json.load(handle)
    except (OSError, ValueError):
        return None


def _format_timedelta(delta):
    """Formats a non-negative :class:`datetime.timedelta` as ``"1d 02:03:04"``.

    Args:
        delta (datetime.timedelta): Elapsed time to format.

    Returns:
        str: A compact, human-readable duration string. Days are omitted
        entirely when zero.
    """
    # A negative delta means the recorded timestamp is in the future
    # relative to "now" — the host's clock stepped backwards (an NTP
    # correction, a VM resume, a manual `date` set) since the daemon wrote
    # it. divmod() on a negative total renders that as nonsense like
    # "-1d 23:59:55", so it's floored at zero: "00:00:00 ago" reads as
    # "just now", which is the closest true statement available.
    total_seconds = max(0, int(delta.total_seconds()))
    days, remainder = divmod(total_seconds, 86400)
    hours, remainder = divmod(remainder, 3600)
    minutes, seconds = divmod(remainder, 60)
    if days:
        return f"{days}d {hours:02d}:{minutes:02d}:{seconds:02d}"
    return f"{hours:02d}:{minutes:02d}:{seconds:02d}"


def _format_paths(paths):
    """Renders the "Paths:" block of a status report.

    Args:
        paths (dict[str, str]): Ordered label-to-path mapping, as passed
            to :func:`format_report`.

    Returns:
        str: A multi-line block indented to match the rest of the report,
        with labels padded to a common width so the paths line up in a
        terminal. An empty mapping produces just the "Paths:" header.
    """
    width = max((len(label) for label in paths), default=0)
    lines = ["  Paths:"]
    lines.extend(f"    {label + ':':<{width + 1}} {path}" for label, path in paths.items())
    return "\n".join(lines)


def needs_restart(state):
    """Whether a daemon last started with a different version from the installed one.

    Installing one daemon updates the code of all of them but restarts only
    that one, so the others keep running their old code until restarted.

    Args:
        state (dict | None): The daemon's recorded status, from
            :func:`load_status`.

    Returns:
        bool: True if it has started, and with another version or one from
        before versions were recorded. False if it has never started.
    """
    return bool(state and state.get("last_started")) and state.get("version") != daemon_version.VERSION


def _format_version(state):
    """Describes a daemon's version for its status report.

    Args:
        state (dict | None): The daemon's recorded status.

    Returns:
        str: The version it last started with, or the installed one if it has
        never started. When the two differ, both, with a note to restart.
    """
    if not needs_restart(state):
        return daemon_version.VERSION
    return (f"{state.get('version') or 'unknown (older)'} "
            f"({daemon_version.VERSION} is installed: restart the daemon to use it)")


def format_report(daemon_name, state, paths=None):
    """Renders a persisted status dict as a human-readable report string.

    Args:
        daemon_name (str): Name to show in the report header.
        state (dict | None): A dict as produced by
            :meth:`StatusTracker._default_state` / persisted by
            :meth:`StatusTracker._save`, typically obtained via
            :func:`load_status`. ``None`` (e.g. the daemon has never run)
            is handled explicitly and produces a "no status recorded yet"
            message rather than raising.
        paths (dict[str, str] | None): Ordered label-to-path mapping of
            the daemon's on-disk locations — its executable, log file and
            .ini config file — as built by each daemon's
            ``status_report.py``. Rendered as a trailing "Paths:" block.
            These come from the caller rather than being derived here
            because every daemon resolves them differently (each has its
            own ``*_CONFIG``/``*_LOG_DIR`` environment overrides), and
            because this module deliberately knows nothing about any
            individual daemon. ``None`` omits the block entirely, so
            existing callers keep their current output.

    Returns:
        str: A multi-line report, suitable for printing directly to a
        terminal by a ``*-status`` control script.
    """
    if state is None:
        no_status = (
            f"{daemon_name}: no status recorded yet "
            "(the daemon has not run since this file's location was last cleared).\n"
            f"  Version:               {_format_version(state)}"
        )
        # The paths are still worth printing here — arguably more so than
        # in the healthy case, since "which .ini was it even reading?" is
        # the first question when a daemon has never successfully run.
        if paths is None:
            return no_status
        return no_status + "\n" + _format_paths(paths)

    now = datetime.datetime.now().astimezone()

    def since(field_name):
        """Time elapsed since a recorded event.

        Args:
            field_name (str): A timestamp key of ``state``.

        Returns:
            str: ``"<duration> ago"``, or ``"never"`` if unset or unparsable.
        """
        parsed = _parse_iso(state.get(field_name))
        if parsed is None:
            return "never"
        return f"{_format_timedelta(now - parsed)} ago"

    def raw(field_name):
        """A recorded timestamp exactly as stored.

        Args:
            field_name (str): A timestamp key of ``state``.

        Returns:
            str: The stored value, or ``"never"`` if unset.
        """
        return state.get(field_name) or "never"

    lines = [
        f"{daemon_name} status:",
        f"  Version:               {_format_version(state)}",
        f"  Last started:          {raw('last_started')}",
        f"  Last error:            {raw('last_error_time')}",
        f"    Detail:              {state.get('last_error_detail') or '(none)'}",
        f"  HTTP requests handled: {state.get('requests_total', 0)}",
        f"    Succeeded:           {state.get('requests_succeeded', 0)}",
        f"    Failed:              {state.get('requests_failed', 0)}",
        f"  Time since last success: {since('last_success_time')}",
        f"  Time since last failure: {since('last_failure_time')}",
    ]
    if paths is not None:
        lines.append(_format_paths(paths))
    return "\n".join(lines)
