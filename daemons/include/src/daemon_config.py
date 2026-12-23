#!/usr/bin/env python3
# daemons/include/src/daemon_config.py
#
# Purpose:
#   Shared .ini reading for every daemon: clear errors for a broken file,
#   literal % in passwords, and checks on server addresses and credentials.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
"""Shared config-file reading and checking for all SenseCAP Weather daemons.

Each daemon's own ``config.py`` knows its sections, keys and limits. What
they have in common is here: opening the ``.ini`` file, turning every way
it can be broken into one :class:`ConfigError`, and checking the values
that would otherwise raise from deep inside ``urllib`` or ``socket`` once
the daemon is running.

No message raised from here quotes the file's contents.
``configparser``'s own messages do (they repeat the offending line), and
that line can be the one holding a password, so they are replaced with
the line number.
"""
import configparser
import urllib.parse


class ConfigError(Exception):
    """Raised for any problem loading or validating a daemon's config file.

    A single exception type (rather than one class per failure mode)
    because every call site treats all config problems the same way: log
    it as an ERROR and refuse to start.
    """


class _LiteralPercentInterpolation(configparser.BasicInterpolation):
    """Reads a value as typed when its ``%`` isn't valid interpolation syntax.

    The daemons used configparser's default interpolation, where a
    literal ``%`` must be written ``%%`` and any other ``%`` raises. A
    file that loaded under those rules still gives exactly the same
    values, including ``%%`` for ``%``; one that used to raise, such as a
    password of ``50%off``, now gives the text as typed.
    """

    def before_get(self, parser, section, option, value, defaults):
        """Returns the value of an option as the daemon should see it.

        Args:
            parser (configparser.RawConfigParser): The parser being read.
            section (str): Section name.
            option (str): Option name.
            value (str): The raw text from the file.
            defaults (Mapping[str, str]): Values ``%(name)s`` may refer to.

        Returns:
            str: The interpolated value, or `value` unchanged if it isn't
            valid interpolation syntax.
        """
        try:
            return super().before_get(parser, section, option, value, defaults)
        except configparser.InterpolationError:
            return value


def _describe_parse_error(exc):
    """Says what's wrong with a file, and where, without quoting it.

    Args:
        exc (configparser.Error): The error ``read_file()`` raised.

    Returns:
        str: e.g. ``"line 4 is not a 'key = value' line"``.
    """
    if isinstance(exc, configparser.MissingSectionHeaderError):
        return f"line {exc.lineno} comes before the first [section] line"
    if isinstance(exc, configparser.DuplicateSectionError):
        return f"line {exc.lineno} repeats a [section] that is already in the file"
    if isinstance(exc, configparser.DuplicateOptionError):
        return f"line {exc.lineno} repeats a key that is already in its section"
    lines = [str(lineno) for lineno, _ in getattr(exc, "errors", [])]
    if lines:
        return f"not a 'key = value' line: line {', '.join(lines)}"
    return f"not a valid .ini file ({type(exc).__name__})"


def read_ini(path, missing_help, percent_escapes=True):
    """Reads a daemon's .ini file.

    Args:
        path (str): The config file.
        missing_help (str): What to tell the user to do if there's no file
            at `path`; appended to "Missing config file at <path>. ".
        percent_escapes (bool): Whether ``%%`` is read as ``%``, as in
            every daemon whose config was first read with configparser's
            default interpolation (see
            :class:`_LiteralPercentInterpolation`). False reads every
            ``%`` exactly as typed.

    Returns:
        configparser.ConfigParser: The parsed file. Reading a value from
        it never raises ``configparser.InterpolationError``.

    Raises:
        ConfigError: If the file is missing, unreadable, not UTF-8 or not
            valid .ini syntax.
    """
    parser = configparser.ConfigParser(
        interpolation=_LiteralPercentInterpolation() if percent_escapes else None
    )
    # "from None" throughout: the original exception's message can hold a
    # line of the file, and must not reappear in a chained traceback.
    try:
        with open(path, encoding="utf-8") as handle:
            parser.read_file(handle)
    except FileNotFoundError:
        raise ConfigError(f"Missing config file at {path}. {missing_help}") from None
    except OSError as exc:
        raise ConfigError(f"{path} could not be read: {exc.strerror or type(exc).__name__}") from None
    except UnicodeDecodeError:
        raise ConfigError(f"{path} could not be parsed: it is not UTF-8 text") from None
    except configparser.Error as exc:
        raise ConfigError(f"{path} could not be parsed: {_describe_parse_error(exc)}") from None
    return parser


def _is_host_name(name):
    """Whether `name` could be looked up as a host name or address.

    Args:
        name (str): A host name, IPv4 or unbracketed IPv6 address.

    Returns:
        bool: False if it is empty, holds whitespace, a control character
        or "/", or can't be encoded for DNS (an empty or over-long label).
    """
    if not name or "/" in name or any(char.isspace() or not char.isprintable() for char in name):
        return False
    try:
        name.encode("idna")
    except UnicodeError:
        return False
    return True


def require_host_name(value, name, path):
    """Checks a server given as a bare host name.

    Args:
        value (str): The configured value.
        name (str): Its key, for the error message.
        path (str): Config file path, for the error message.

    Returns:
        str: `value`, unchanged.

    Raises:
        ConfigError: If it could never be a host name (see :func:`_is_host_name`).
    """
    if not _is_host_name(value):
        raise ConfigError(f"{path}: {name} must be a host name or IP address, without http:// or a path")
    return value


def require_http_url(value, name, path):
    """Checks a server given as a URL.

    Args:
        value (str): The configured value.
        name (str): Its key, for the error message.
        path (str): Config file path, for the error message.

    Returns:
        str: `value`, unchanged.

    Raises:
        ConfigError: If it isn't an http:// or https:// URL with a usable
            host and port, or has a space, control character or (after
            the host) non-ASCII character in it.
    """
    try:
        parts = urllib.parse.urlsplit(value)
        usable = (
            parts.scheme in ("http", "https")
            and _is_host_name(parts.hostname)
            and parts.port != 0  # .port raises ValueError if it isn't 0-65535
            and (parts.path + parts.query).isascii()
            and not any(char.isspace() or not char.isprintable() for char in value)
        )
    except ValueError:
        usable = False
    if not usable:
        raise ConfigError(f"{path}: {name} must be a full web address starting with http:// or https://")
    return value


def require_encodable(value, name, path, encoding):
    """Checks a credential can be sent in a protocol that limits its characters.

    Args:
        value (str): The configured value; never quoted in the error.
        name (str): Its key, for the error message.
        path (str): Config file path, for the error message.
        encoding (str): What the protocol sends it as: ``"latin-1"`` for
            an HTTP header, ``"ascii"`` for an APRS-IS line.

    Returns:
        str: `value`, unchanged.

    Raises:
        ConfigError: If it has a line break or other control character, or
            one `encoding` doesn't have.
    """
    try:
        usable = all(byte >= 0x20 and byte != 0x7F for byte in value.encode(encoding))
    except UnicodeEncodeError:
        usable = False
    if not usable:
        raise ConfigError(f"{path}: {name} contains a character that can't be sent to the server")
    return value
