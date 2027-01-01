# Security policy

## Reporting a vulnerability

Please report security vulnerabilities privately, not in a public issue. Use
GitHub's private reporting:
<https://github.com/dewmercer/SenseCAPWeather/security/advisories/new>
(or, on this repository's **Security** tab, choose **Report a vulnerability**).
Only the maintainer sees the report.

Helpful things to include:

- which part is affected: an app (iPhone/iPad, Apple Watch, Mac, Windows,
  Android), the SenseCAP Indicator, reTerminal E1002, 7.5-inch kit or 2.9-inch display
  firmware, the Apache web page, or one of the daemons;
- the version (shown in the app's **Settings → About**, or the release you
  downloaded);
- how to reproduce it, and what an attacker could gain.

You should hear back within a week. Please give a reasonable time to fix
the problem before disclosing it publicly.

## What's supported

Only the latest release, and the `main` branch, get security fixes.

## Scope notes

- Your SenseCAP Application ID and API Key never leave your devices except
  to go to SenseCAP itself, or, if you turn on sharing on an Apple device,
  into your own end-to-end-encrypted iCloud Keychain. See
  [PRIVACY.md](PRIVACY.md).
- Problems in SenseCAP's own services, or in the weather services the apps
  read (National Weather Service, Open-Meteo, RainViewer), should go to
  those providers.
