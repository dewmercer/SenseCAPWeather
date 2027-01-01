# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project status

Every platform and daemon below is feature-complete; [README.md](README.md)'s platform table is the summary, and [seeed_studio/indicator/README.md](seeed_studio/indicator/README.md)'s "Status" covers the hardware-verified Indicator firmware. The 7.5-inch black-and-white kit (`seeed_studio/xiao75/`) is supported from 1.4.1 but hasn't yet run on the kit, and neither has the 2.9-inch four-colour display's (`seeed_studio/xiao29/`), which is for USB power only so far. The Android app has been checked on the emulator against the live station, but its Indicator pairing hasn't yet run against real hardware (the emulator has no Bluetooth). Every publisher has been tested against its live service except the MQTT publisher, which hasn't yet run against a live Home Assistant. End-user setup and usage are in [USING.md](USING.md).

## Coding standards

* All files shall be commented in the language's standard comment style.

* All files, where appropriate, should start with the file's path relative to the repo root.  For example:
```
// windows/AstroForecast.Core/Sky/Planets.cs
```

* All files, where appropriate, should then contain a Purpose comment stating the purpose of the files contained in the file.  For example:
```
// Purpose:
//   Planet positions and when each planet is up during a night.
```

* All files, where appropriate, should contain a license identifier in SPDX format as well as a copyright notice.  For example:
```
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT
```
  **Except in `seeed_studio/`** (the Indicator, reTerminal, 7.5-inch kit and 2.9-inch display firmware), which is under the PolyForm Noncommercial License: use `SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0` there, followed by the line `Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather`. Generated Montserrat and Noto Sans SC fonts are `OFL-1.1`, and code ported from another project adds that project's licence (`PolyForm-Noncommercial-1.0.0 AND Apache-2.0`).

* All static variables, constants, defines, etc. shall be commented and, where appropriate, should have their valid ranges specified.  For example:
```
// Specifies the debug level of the foo action. Valid range is 0 to 17
#define DEBUG_LEVEL=3

// File local state
static State localState = {};
```

* All methods and functions shall be documented with their purpose as well as their arguments and return values including valid ranges where appropriate. Exceptions thrown shall also be documented including the conditions under which they are thrown. For example, in c# this would look something like this:
```
/// Converts theFoo to a string
/// <param name="theFoo">The foo to convert.  Must be in the range 3 to 7.</param>
/// <returns>The value of <paramRef name="theFoo"> as a string.</returns>
/// <exception cref="ArgumentOutOfRangeException">When theFoo is less than 3 or greater than 7.</exception>
public string FooToString(Foo theFoo){//do something interesting};
```

* Exclude markdown files from the previously mentioned rules.

* When an application includes data pulled from a third party data source appropriate attribution shall be made in the app.

## Commands (Apache implementation)

All commands assume the repo root as cwd. No third-party packages are required — the CGI scripts use only the Python 3 standard library.

- Set up credentials (once): `cp apache/config/config.ini.example apache/config/config.ini` and fill in your SenseCAP API ID/key. This file is gitignored — never commit it.
- Syntax-check the CGI scripts: `python3 -m py_compile apache/cgi-bin/*.py`
- Run a single endpoint directly (no Apache needed) by setting `QUERY_STRING` and executing it as a script — CGI scripts read params from that env var and write an HTTP-style response (status/header lines, then JSON) to stdout:
  ```
  QUERY_STRING="device_eui=2CF7F1C0XXXXXXXX" python3 apache/cgi-bin/view_latest_telemetry_data.py
  ```
- Run the unit tests (stdlib `unittest`, no third-party test packages): `python3 -m unittest discover -s apache/tests -v`. `tests/testutil.py` points `SENSECAP_APACHE_DATA_DIR` at a temp directory, so tests never touch the real `apache/data/` (the Records card's per-day store — gitignored, created by `scripts/install_pi.sh` owned by `www-data`).
- Full local Apache setup/reload steps (macOS httpd vs Raspberry Pi apache2) are in [apache/README.md](apache/README.md).

## Commands (iOS implementation)

No third-party dependencies (Apple frameworks only, no CocoaPods/SPM packages) — **with one deliberate, documented exception**: Espressif's `ESPProvision` SDK, added as a Swift Package (`ios/project.yml`'s `packages:` block), used only by `Networking/IndicatorProvisioningClient.swift` to pair with a SenseCAP Indicator over BLE (Espressif's own `wifi_provisioning`/protocomm protocol, used by the Indicator firmware — see `seeed_studio/shared/weather_core/net/provisioning.c`). Hand-rolling that protocol's session-security handshake in Swift was considered and rejected in favor of Espressif's own official client.

**`xcodebuild` rules (iOS, macOS and watchOS):**
- Always pass `-derivedDataPath <scratch dir>` to command-line builds, and never clean the shared `~/Library/Developer/Xcode/DerivedData` while Xcode is running (`pgrep -x Xcode`) — a CLI `clean build` there once wiped SwiftProtobuf's build products in the middle of an Xcode build, and recovering took a Product → Clean Build Folder. Delete the scratch folder afterwards. The commands below omit the flag for brevity.
- iOS project: use `-destination`, never a bare `-sdk`. The `SenseCAP_Weather` target embeds the watch app, and `-sdk` forces every target in the graph into one platform's build directory, failing with "Multiple commands produce ... SenseCAP_Weather.app" (and making the watch asset catalog demand a locally installed watchOS Simulator runtime).
- iOS app: use `-scheme SenseCAP_Weather`, never `-target SenseCAP_Weather`. Only a scheme build resolves the `ESPProvision` package graph; `-target` fails with "unable to resolve module dependency: 'SwiftProtobuf'", even right after `-resolvePackageDependencies`. The watch target has no packages, so `-target` is fine for it alone, as is the macOS project.

- Regenerate the Xcode project after editing `ios/project.yml` (requires `brew install xcodegen` once): `cd ios && xcodegen generate` — this project now also defines the embedded watchOS companion target (see "Commands (watchOS implementation)" below), so this is the one `xcodegen generate` for both. **Signing, project-level build settings, and the `SenseCAP_Weather` scheme's Release/no-debugger Run action are all declared in `ios/project.yml`** — change them there, not in Xcode's UI, since regenerating rewrites the `.xcodeproj` wholesale and silently reverts anything set only in Xcode (the app targets use manual ad-hoc signing; see [ios/README.md](ios/README.md)'s "Signing and deployment").
- Compile-check from the command line: `xcodebuild -project ios/SenseCAP_Weather.xcodeproj -scheme SenseCAP_Weather -destination 'generic/platform=iOS' CODE_SIGNING_ALLOWED=NO build` (see the `xcodebuild` rules above).
- Run the `SenseCAP_WeatherTests` unit test target (XCTest, no third-party test packages): `xcodebuild -project ios/SenseCAP_Weather.xcodeproj -scheme SenseCAP_Weather -destination 'platform=iOS Simulator,name=iPhone 12,OS=26.5' test`. Keep the `OS=`: without it xcodebuild assumes the newest installed iOS runtime, and the iPhone 12 simulator only exists on 26.5 here, so the destination fails to match. Omit `CODE_SIGNING_ALLOWED=NO` here — an unsigned test bundle can't read/write the Keychain, which `KeychainStoreTests`/`CredentialsStoreTests` need; Simulator automatic signing needs no paid account.
- The project also defines two WidgetKit extensions: `SenseCAP_Weather Widgets` (iOS, embedded in the app) and `SenseCAP_Weather Watch Widgets` (watch complications, embedded in the watch app), both compiled from `ios/Widgets/Shared/WeatherWidget.swift`. They get credentials, units and position from the app through a shared **keychain access group** (`$(AppIdentifierPrefix)org.davemercer.sensecapweather.shared`, first in every target's `keychain-access-groups`), not an App Group — the wildcard ad-hoc profile can't carry App Groups. See ios/README.md's "Widgets".
- App Store / TestFlight builds: `ios/ExportOptions-AppStore.plist` (archive, then `xcodebuild -exportArchive ... -allowProvisioningUpdates`); every shipping target bundles `ios/Privacy/PrivacyInfo.xcprivacy`, and `NSCameraUsageDescription` must stay (ESPProvision links camera APIs). Steps and the App Store Connect checklist: [ios/README.md](ios/README.md)'s "App Store and TestFlight".
- Full setup/architecture notes are in [ios/README.md](ios/README.md).

## Commands (macOS implementation)

Also no third-party dependencies. A native port of the iOS app (see below) — most commands mirror it exactly, just with `macos/` in place of `ios/` and no simulator/device destination to pick (it just builds for the host Mac):

- Regenerate the Xcode project after editing `macos/project.yml`: `cd macos && xcodegen generate`
- Compile-check from the command line: `xcodebuild -project macos/SenseCAP_Weather.xcodeproj -target SenseCAP_Weather -sdk macosx CODE_SIGNING_ALLOWED=NO build`
- Run the `SenseCAP_WeatherTests` unit test target: `xcodebuild -project macos/SenseCAP_Weather.xcodeproj -scheme SenseCAP_Weather -sdk macosx test` (also omit `CODE_SIGNING_ALLOWED=NO`, same Keychain reasoning as iOS above).
- The project embeds a sandboxed `SenseCAP_Weather Widgets` extension (also compiled from `../ios/Widgets/Shared`). Unlike iOS, its config handover is a 0600 JSON file in the App Group container `439DFSB44F.org.davemercer.sensecapweather`, because macOS keychain sharing needs a provisioning-profile-backed entitlement, which the widget extension doesn't have (see macos/README.md's "Station cards and widgets"). The app itself does have one, for sharing credentials through iCloud Keychain (`keychain-access-groups` in `macos/project.yml`; see ios/README.md's "Sharing credentials between devices").
- The Mac app is sandboxed (Mac App Store requirement) — new file/system access needs an entitlement in `project.yml`. App Store builds: `macos/ExportOptions-AppStore.plist`; see [macos/README.md](macos/README.md)'s "App Store and TestFlight".
- Full setup/architecture notes, and what's different from iOS, are in [macos/README.md](macos/README.md).

## Commands (watchOS implementation)

Also no third-party dependencies. Complements (doesn't replace) the iOS app — and unlike macOS, it isn't a separate Xcode project: its code lives right inside `ios/`, at `ios/SenseCAP_Weather Watch App/` (a sibling of `ios/SenseCAP_Weather/`, the iOS app's own directory — Apple's traditional layout for a watch companion target added via Xcode's own "Add Target → Watch App"), and it's built as an **embedded target inside `ios/SenseCAP_Weather.xcodeproj`** (`ios/project.yml` defines both targets — see [ios/SenseCAP_Weather Watch App/README.md](ios/SenseCAP_Weather%20Watch%20App/README.md)'s "Embedded target" — so that installing the iOS app on a device also installs the paired watch app automatically, the way Apple's own watch-app template works). There's no separate `.xcodeproj` for it.

- Regenerate the Xcode project after editing `ios/project.yml` (which now includes the `SenseCAP_Weather Watch App` target): `cd ios && xcodegen generate` — same command as the iOS section above, since it's the same project.
- Compile-check the watch target from the command line: `xcodebuild -project ios/SenseCAP_Weather.xcodeproj -target "SenseCAP_Weather Watch App" -destination 'generic/platform=watchOS' CODE_SIGNING_ALLOWED=NO build` (see the `xcodebuild` rules in the iOS section).
- Compile-check the iOS target (which pulls in the watch target as an embedded dependency) with the iOS section's `-scheme SenseCAP_Weather` command.
- Run the `SenseCAP_Weather Watch AppTests` unit test target: `xcodebuild -project ios/SenseCAP_Weather.xcodeproj -scheme "SenseCAP_Weather Watch App" -destination 'platform=watchOS Simulator,name=Apple Watch Series 4 (44mm),OS=10.5' test` (any installed watchOS Simulator satisfying the 10.0 deployment target works; adjust the device/OS to what's installed locally). `SenseCAPClient.fetchDeviceInfo()`'s one POST call is tested via its extracted `parseDeviceInfo(from:deviceEUI:)` rather than end-to-end — see `ios/SenseCAP_Weather Watch AppTests/Support/MockURLProtocol.swift`'s doc comment for why (the watchOS Simulator's URL loading system doesn't route POST-with-body requests through a custom `URLProtocol`, unlike iOS/macOS).
- Full architecture notes, what's different from iOS, and the WatchConnectivity pairing story are in [ios/SenseCAP_Weather Watch App/README.md](ios/SenseCAP_Weather%20Watch%20App/README.md).

## Commands (Windows implementation)

No third-party dependencies — .NET 8's own base class libraries, WPF, and `Windows.Devices.Geolocation` (the WinRT projection of the Windows SDK that ships with the .NET SDK itself) cover everything, the same no-exception shape as macOS/watchOS.

- Build/run: `cd windows && dotnet run --project SenseCAP_Weather` (or open `SenseCAP_Weather.sln` in Visual Studio and press F5) — a plain `.csproj` is already the source of truth, no XcodeGen-equivalent project-generation step.
- Compile-check from the command line: `dotnet build windows/SenseCAP_Weather/SenseCAP_Weather.csproj` — on a non-Windows host (e.g. macOS), add `-p:EnableWindowsTargeting=true`; that compile-checks the WPF app and builds the test project, but the tests themselves can only run on Windows.
- Run the `SenseCAP_WeatherTests` unit test target (MSTest, no third-party test packages): `dotnet test windows/SenseCAP_WeatherTests/SenseCAP_WeatherTests.csproj`. `CredentialsStoreTests`/`CredentialManagerStoreTests` exercise the real Windows Credential Manager and a real settings file, clearing them before/after each test — the same "against the real Keychain/UserDefaults" approach the iOS/macOS suites use. `SenseCAP_WeatherTests/AssemblyStorageScope.cs` sets `SENSECAP_WEATHER_STORAGE_SCOPE=tests` before any test runs, which moves both stores aside (`%LOCALAPPDATA%\SenseCAP_Weather.tests\settings.json`, and a `SenseCAP_Weather.credentials.tests:` Credential Manager prefix), so a test run can only destroy its own scope and never the real SenseCAP credentials saved on the machine.
- Full setup/architecture notes, and what's different from macOS/iOS, are in [windows/README.md](windows/README.md).

## Commands (Android implementation)

Kotlin + Jetpack Compose, in `android/`. **The one platform that deliberately uses third-party libraries** (OkHttp, osmdroid, Espressif's `esp-idf-provisioning-android`, and what they bring in): Android has no built-in map view, BLE provisioning client or modern HTTP client. Every library, its licence and why it's there is in [android/README.md](android/README.md)'s "Third-party software"; the app's Settings → About → Third-Party Licences page (`ui/ThirdParty.kt`, licence texts in `app/src/main/assets/licenses/`) must list the same. When adding a dependency, update both, check `./gradlew :app:dependencies --configuration releaseRuntimeClasspath` for what it drags in transitively, and test the **release** APK (R8 keep rules live in `app/proguard-rules.pro`). The ESP library's QR-scanner dependencies (ML Kit, Play services, Firebase data-transport, CameraX, ZXing) are excluded in `app/build.gradle.kts` on purpose — they'd add Google telemetry and closed-source code — so don't re-add them.

All Gradle commands run from `android/` with `JAVA_HOME` set to Android Studio's bundled JDK (`export JAVA_HOME="/Applications/Android Studio.app/Contents/jbr/Contents/Home"`).

- Build the APK (the build output is an APK, not an App Bundle): `./gradlew assembleRelease` → `app/build/outputs/apk/release/app-release.apk`, signed with the key in `android/keystore.properties` (gitignored, never commit it or any `*.jks`/`*.keystore`; it falls back to the debug key with a warning when absent). `./gradlew assembleDebug` for a debug build.
- Run the JVM unit tests: `./gradlew testDebugUnitTest` (one class: `--tests '*RecordsStoreTest'`). `TranslationsTest` fails if any `values-*/strings.xml` is missing a key or changes a placeholder.
- Run the instrumented test (the real Android Keystore) with an emulator running: `./gradlew connectedDebugAndroidTest`.
- Install on the emulator/phone: `adb install -r app/build/outputs/apk/release/app-release.apk`. The debug and release builds are signed with different keys, so switching between them needs an `adb uninstall org.davemercer.sensecapweather` first (which clears the saved credentials).
- Full design, what differs from iOS, storage locations and the release-signing setup: [android/README.md](android/README.md).

## Shared display code

`seeed_studio/shared/` holds three ESP-IDF components: `weather_core/` (SenseCAP and air-quality clients, Wi-Fi, clock, Bluetooth pairing, saved settings, calculations, translations) and `device_web/` (the setup and settings web pages, their server, and the display's own setup Wi-Fi network), which every display uses, and `epaper_app/` (the whole e-paper app), which the reTerminal, the 7.5-inch kit and the 2.9-inch display use. **Build every firmware after changing `weather_core` or `device_web`, and the three e-paper ones after changing `epaper_app`.** A screen narrower than 800 pixels gets the pages in `epaper_app/ui/small_pages.c`. Dependencies go one way (`main` → `epaper_app` → `device_web` → `weather_core`), and boards differ through the `board_t` and `board_profile_t` each `main.c` passes in, never through `#if`s. Design: [seeed_studio/shared/README.md](seeed_studio/shared/README.md).

## Commands (Indicator implementation)

`seeed_studio/` holds the Indicator, reTerminal, 7.5-inch kit and 2.9-inch display firmware, the `LICENSE` and `NOTICE` they share, and [the flashing guide](seeed_studio/FLASHING.md) for Mac, Windows and Linux; see [seeed_studio/README.md](seeed_studio/README.md).

**Keep `seeed_studio/FLASHING.md` covering every port in `seeed_studio/`.** When adding a port, or changing how one is connected, flashed, backed up or named in releases, update the guide in the same change; [seeed_studio/README.md](seeed_studio/README.md#adding-another-display)'s "Adding another display" lists what it must cover.

**Only ESP-IDF 5.x is supported (5.1 or later; use 5.3.5). 6.x doesn't work, and the build refuses it.** To build in Espressif's Docker image instead of a local ESP-IDF: `bash seeed_studio/docker_build.sh [indicator] [reterminal] [xiao75] [xiao29]` (output in each `build-docker/`; its image and CI's Seeed commit are pinned). Each firmware (`indicator/`, `reterminal/`, `xiao75/`, `xiao29/`) is a separate ESP-IDF project that needs only `shared/` beside it; in VS Code open its directory, or `seeed_studio/seeed_studio.code-workspace` for all of them. The version is `CONFIG_APP_PROJECT_VER` in each `sdkconfig.defaults` (menuconfig: Application manager). **An existing `sdkconfig` keeps its old version**, so after a bump delete it or change it in menuconfig; the build warns. The ESP-IDF extension writes machine-specific settings to `.vscode/settings.json`, so that file is ignored: never commit it.

Firmware for the SenseCAP Indicator hardware (ESP32-S3 + RP2040 touchscreen display), living in `seeed_studio/indicator/`. Unlike the other platform targets, it depends on an external prerequisite that isn't part of this repo: Seeed's own `SenseCAP_Indicator_ESP32` reference firmware repo, cloned as a sibling directory, for its board-support code (display/touch/RP2040-link bring-up) — see [seeed_studio/indicator/README.md](seeed_studio/indicator/README.md)'s "Toolchain" for why that isn't vendored in here instead.

- One-time setup: install ESP-IDF (verified against v5.3.5) and clone the board-support prerequisite alongside this repo: `cd .. && git clone https://github.com/Seeed-Solution/SenseCAP_Indicator_ESP32.git` (or point `SENSECAP_INDICATOR_BSP_DIR` at wherever you keep it).
- Configure + build (from a shell with ESP-IDF's `export.sh` sourced): `cd seeed_studio/indicator && idf.py set-target esp32s3 && idf.py build`.
- Flash + monitor over USB: `idf.py -p <PORT> flash monitor`.
- Run the host tests, which cover every display (calculations, translations, Wi-Fi, saved settings, network clients and the e-paper pages) with the host's C compiler: `bash seeed_studio/shared/host_tests/run.sh [DIRECTORY]`. They need cJSON's source, from ESP-IDF or `libcjson-dev`; with `DIRECTORY`, the e-paper pages are saved there as PNGs.
- Full layout, verified build notes, scope, and the credential-provisioning design (an iOS-side "Add SenseCAP Indicator or ePaper Display" pairing flow, not on-device text entry) are in [seeed_studio/indicator/README.md](seeed_studio/indicator/README.md).

## Commands (reTerminal implementation)

Firmware for Seeed's reTerminal E1002 (ESP32-S3, 7.3" six-colour e-paper, battery), in `seeed_studio/reterminal/`. ESP-IDF 5.x only (use 5.3.5); no board-support repo. Its `main/` holds only the board: the app is `seeed_studio/shared/epaper_app/`. Tested on hardware over USB, not yet on battery.

- Build: `cd seeed_studio/reterminal && idf.py set-target esp32s3 && idf.py build`. Flash: `idf.py -p <PORT> flash monitor` (back up the original firmware first; see its README).
- Host tests: `bash seeed_studio/shared/host_tests/run.sh [DIRECTORY]`, which also draws every page.
- Behaviour, layout, pairing and what's still to check on a device: [seeed_studio/reterminal/README.md](seeed_studio/reterminal/README.md).

## Commands (7.5-inch black-and-white kit)

`seeed_studio/xiao75/` is the reTerminal firmware for Seeed's TRMNL 7.5" (OG) DIY Kit (XIAO ESP32-S3 Plus). It holds only the board's description, screen driver and build files; the app is `seeed_studio/shared/epaper_app/`. Not yet run on the kit.

- Build: `cd seeed_studio/xiao75 && idf.py set-target esp32s3 && idf.py build`.
- Host tests: `bash seeed_studio/shared/host_tests/run.sh [DIRECTORY]`; this one's pages go in `DIRECTORY/xiao75`.
- Pins, differences and what's still to check: [seeed_studio/xiao75/README.md](seeed_studio/xiao75/README.md).

## Commands (2.9-inch four-colour display)

`seeed_studio/xiao29/` is the e-paper app for a XIAO ESP32-S3 Plus on Seeed's ePaper Driver Board with the 2.9" 296x128 black/white/yellow/red panel: one button (BOOT), no battery support yet, small pages. Not yet run on the device.

- Build: `cd seeed_studio/xiao29 && idf.py set-target esp32s3 && idf.py build`.
- Host tests: `bash seeed_studio/shared/host_tests/run.sh [DIRECTORY]`; this one's pages go in `DIRECTORY/xiao29`.
- Parts, pins and what's still to check: [seeed_studio/xiao29/README.md](seeed_studio/xiao29/README.md).

## Commands (daemons implementation)

Also no third-party dependencies. A separate, host-level component from the platform targets above — Ubuntu 26 Server background services (not user-facing apps), living in `daemons/`, that poll SenseCAP and push to third-party weather aggregators. The poller (`daemons/poller/`), the Weather Underground publisher (`daemons/publishers/weather_underground/`), the CWOP publisher (`daemons/publishers/cwop/`), the PWSWeather publisher (`daemons/publishers/pwsweather/`), the Windy publisher (`daemons/publishers/windy/`), the Weathercloud, OpenWeatherMap and AWEKAS publishers (`daemons/publishers/weathercloud/`, `openweathermap/`, `awekas/`), the MQTT / Home Assistant publisher (`daemons/publishers/mqtt/`), and the notifier (`daemons/notifier/`); see [daemons/README.md](daemons/README.md) for all ten, any further planned daemons, and the shared code (`daemons/include/`) they use.

- Syntax-check every daemon and the shared code: `python3 -m py_compile daemons/include/src/*.py daemons/poller/src/*.py daemons/notifier/src/*.py daemons/publishers/*/src/*.py`
- The version all the daemons report is `VERSION` in `daemons/include/src/daemon_version.py`. Bump it with the apps'; a test fails if it differs from `MARKETING_VERSION` in `macos/project.yml`.
- Run the unit tests (stdlib `unittest`; each daemon has its own `tests/` dir, so loop over them — new publishers are picked up automatically):
  ```
  for d in daemons/include daemons/poller daemons/notifier daemons/publishers/*; do python3 -m unittest discover -s "$d/tests" -v || break; done
  ```
  One daemon alone: `python3 -m unittest discover -s daemons/publishers/cwop/tests -v`.
- Run any daemon in the foreground without installing: `SENSECAP_<NAME>_CONFIG=/path/to/file.ini SENSECAP_<NAME>_LOG_DIR=/tmp/log python3 <script>`, adding `--once` to run a single cycle and exit. The `_LOG_DIR` variable is required for any non-installed run, since the default `/var/log/sensecap-weather` is only writable once `install.sh` has created it. Everything except the poller watches the fixed, non-configurable `/var/tmp/SenseCAP.data`, so a local run needs the poller (or a hand-written file of that shape) writing there.

  | Daemon | `<NAME>` | Script | Extra flags / notes |
  |---|---|---|---|
  | Poller | `POLLER` | `daemons/poller/src/poller.py` | Writes `/var/tmp/SenseCAP.data` |
  | Weather Underground | `WU_PUBLISHER` | `daemons/publishers/weather_underground/src/publisher.py` | |
  | CWOP | `CWOP_PUBLISHER` | `daemons/publishers/cwop/src/publisher.py` | `--calc-passcode CALLSIGN`; raw APRS-IS TCP, needs `latitude`/`longitude` in its config |
  | PWSWeather | `PWSWEATHER_PUBLISHER` | `daemons/publishers/pwsweather/src/publisher.py` | Copy of the WU publisher with a different endpoint/credentials/response check |
  | Windy | `WINDY_PUBLISHER` | `daemons/publishers/windy/src/publisher.py` | Enforces Windy's 5-minute rate and 2-hour age limits itself |
  | Weathercloud | `WEATHERCLOUD_PUBLISHER` | `daemons/publishers/weathercloud/src/publisher.py` | 10-minute minimum for free accounts |
  | OpenWeatherMap | `OWM_PUBLISHER` | `daemons/publishers/openweathermap/src/publisher.py` | Registers the station via Stations API 3.0 on first run |
  | AWEKAS | `AWEKAS_PUBLISHER` | `daemons/publishers/awekas/src/publisher.py` | |
  | MQTT / Home Assistant | `MQTT_PUBLISHER` | `daemons/publishers/mqtt/src/publisher.py` | Own stdlib MQTT 3.1.1 client (`src/mqtt_client.py`, no `paho-mqtt`); needs a broker (Mosquitto) that Home Assistant also uses |
  | Notifier | `NOTIFIER` | `daemons/notifier/src/notifier.py` | `--test` sends one test notification. Not a publisher: sends [ntfy](https://ntfy.sh) pushes when the station stops reporting, goes offline or runs low on battery, and for NWS alerts when its config has an `[nws]` section with latitude/longitude |

  Protocol, unit-conversion and rate-limit details are in each daemon's README.
- Install any of them as a systemd service on Ubuntu 26 Server (creates an unprivileged `sensecap` account shared by all of them, deploys to `/opt/sensecap-weather`, prompts for credentials/interval): `sudo bash daemons/poller/installer/install.sh` / `sudo bash daemons/publishers/weather_underground/installer/install.sh` / `sudo bash daemons/publishers/cwop/installer/install.sh` / `sudo bash daemons/publishers/pwsweather/installer/install.sh` / `sudo bash daemons/publishers/windy/installer/install.sh` (likewise `daemons/publishers/{weathercloud,openweathermap,awekas,mqtt}/installer/install.sh` and `daemons/notifier/installer/install.sh`). Reverse with the matching `uninstall.sh` in each daemon's `installer/` — each only removes its own files, only tearing down the shared account/directories once no sibling daemon is left installed.
- Full layout, config format, output data file format, and scheduling rules are in [daemons/poller/README.md](daemons/poller/README.md); each publisher's unit-conversion table and data-file-watching rules are in its own README: [weather_underground](daemons/publishers/weather_underground/README.md), [cwop](daemons/publishers/cwop/README.md), [pwsweather](daemons/publishers/pwsweather/README.md), [windy](daemons/publishers/windy/README.md).

## Git hooks, CI and security checks

- Enable the versioned hooks once per clone: `bash scripts/setup_git_hooks.sh` (sets `core.hooksPath` to `.githooks/`). **pre-commit** runs `scripts/ci/check_repo_hygiene.sh --staged` (refuses `config.ini`, keystores, provisioning profiles, `.env` files, private keys and API-token-shaped strings, and new files over 5 MiB), `git diff --cached --check`, Python syntax, `shellcheck -S error` and JSON validity. **commit-msg** requires a title of at most 72 characters, a blank line and a body (merge/revert/fixup commits exempt) and rejects `Co-Authored-By:` trailers. **pre-push** runs the Apache and daemon tests and the displays' host tests. `--no-verify` skips them once; CI repeats the same checks.
- CI (`.github/workflows/ci.yml`) runs the hygiene script plus `shellcheck -S error` on every `*.sh`, then every platform's tests, and builds every display firmware with `seeed_studio/docker_build.sh`. `dependency-review.yml` blocks pull requests that add a high-severity vulnerable dependency; `scorecard.yml` grades the repo's supply-chain practices weekly into code scanning. Every action is pinned to a full commit SHA with its version in a comment (Dependabot bumps both); keep it that way when adding one. Jobs have `timeout-minutes`, read-only token permissions and checkouts that don't persist the token.
- GitHub-side settings (already on): secret scanning with push protection, Dependabot security updates, private vulnerability reporting, CodeQL default setup, a "Protect main" ruleset (no deletion, no force-push), read-only default workflow token.

## Releases, TestFlight and screenshots

- GitHub release downloads (notarized Mac `.dmg`, self-contained Windows x64/arm64 `.zip`s, the release-signed Android `.apk`, Indicator, reTerminal, 7.5-inch kit and 2.9-inch display full/app `.bin`s, `SHA256SUMS.txt`; pass `mac windows android indicator reterminal xiao75 xiao29` for all of them): `NOTARY_PROFILE=sensecap-notary bash scripts/release/build_release.sh`, into the gitignored `build/release/<version>/`. It builds only — publishing is manual, with the notes in `scripts/release/notes/`. The version comes from `MARKETING_VERSION` in `macos/project.yml`, and the script stops unless `<Version>` in the Windows `.csproj`, `versionName` in `android/app/build.gradle.kts` and `CONFIG_APP_PROJECT_VER` in the `sdkconfig.defaults` of `seeed_studio/indicator/`, `seeed_studio/reterminal/`, `seeed_studio/xiao75/` and `seeed_studio/xiao29/` match it, so bump all seven together (and raise Android's `versionCode`). The Android build also stops without `android/keystore.properties`. See [scripts/release/README.md](scripts/release/README.md).
- TestFlight: `bash scripts/testflight/upload_to_testflight.sh [ios|mac] [--export-only] [--build N]` archives and uploads the iOS app (with watch app and widgets) and/or the Mac app; every upload needs a higher build number than the last. See [scripts/testflight/README.md](scripts/testflight/README.md).
- App Store screenshots: `bash scripts/app_store_screenshots/take_screenshots.sh`, writing into the checked-in `screenshots/` (iPhone, iPad, Apple Watch Series 4 44mm, Mac). See [scripts/app_store_screenshots/README.md](scripts/app_store_screenshots/README.md).

## Pi backups

`scripts/pi_backup/` backs up the Raspberry Pi that runs the daemons, the Apache endpoints, Home Assistant (Container, in Docker) and Mosquitto: `sensecap-backup-archive.sh` (installed on the Pi at `/usr/local/sbin/sensecap-backup-archive`) writes a tar.gz of configs, credentials, daemon state and a consistent Home Assistant database snapshot to stdout, and `pull-pi-backup.sh`, run hourly on the Mac by a launchd job, saves one a day to `~/Backups/<host>/`, keeping 30 days. Install/reinstall with `bash scripts/pi_backup/install-mac.sh`. What's included and how to restore are in [scripts/pi_backup/README.md](scripts/pi_backup/README.md). If a new daemon keeps state or config somewhere other than `/etc/sensecap-weather` or `/var/tmp/sensecap-*`, add that path to `sensecap-backup-archive.sh`.

## Project purpose

A multi-platform application that pulls weather data from the SenseCap Portal (https://sensecap.seeed.cc/portal/) and displays it, using the SenseCAP HTTP APIs documented at https://sensecap-docs.seeed.cc/introduction.html (device data API: https://sensecap-docs.seeed.cc/device_data.html).

## Architecture

[docs/DESIGN.md](docs/DESIGN.md) is the cross-platform design and maintenance reference: how each client and daemon is built, what they share and what they deliberately don't. Read it before a change that has to land on several platforms.

Seven user-facing platform targets, each an **independent** client of SenseCAP (and, where relevant, NWS/Open-Meteo) with no shared server or process between them — implementation order below doesn't imply a runtime dependency:

1. **Apache Web Server** (macOS and Raspberry Pi), in `apache/` — each SenseCAP Device Data API endpoint is a standalone Python 3 CGI script run by `mod_cgi`, no long-running app process. Two endpoints (`current_weather.py`/`current_weather_txt.py`) aren't passthroughs: they render the latest telemetry as human-readable HTML, pulling in an NWS forecast, NWS alert banners (`_nws_alerts.py`) and an Open-Meteo air-quality tile using the station's own registered SenseCAP position for all three. `view_latest_telemetry_data` (and the two HTML pages, which reuse it) is cached for 5 minutes keyed off the reading's own timestamp, since SenseCAP only refreshes that data on its own ~5-minute cadence; time-ranged/history endpoints are intentionally left uncached. `current_weather.py` also renders the station cards every platform shares (Sun & Moon, Derived, Records, Wind Rose, and a Leaflet/RainViewer Radar map); Records persist per-day summaries under `apache/data/` so they outlast SenseCAP's ~3-month history. Full design (caching internals, module layout, endpoint table): [apache/README.md](apache/README.md).
2. **iOS app** (iPhone/iPad, `ios/`) and **macOS app** (`macos/`) — SwiftUI, Apple frameworks only, no server in between. macOS is a file-by-file port of iOS rather than an independent design: `Models/`, `Networking/`, `Formatting/` are identical apart from three deliberate one-line differences (`NWSClient.swift`'s `User-Agent` string, and a platform name in two doc comments — `Credentials.swift`, `Measurement.swift`) and `SharedCredentialsStore.swift`'s two header lines naming its own path, and `Views/` differs only where an API doesn't exist on macOS. Both intentionally duplicate (rather than share/call into) the Apache backend's logic — labels/units/icons, unit conversions, the Air Quality tile's SenseCAP-position sourcing, the NWS forecast grids. Full designs: [ios/README.md](ios/README.md), [macos/README.md](macos/README.md).
3. **watchOS app** (`ios/SenseCAP_Weather Watch App/`) — a satellite of the iOS app rather than a fully independent target. Its code lives inside `ios/`, as a sibling of the iOS app's own `ios/SenseCAP_Weather/` directory (Apple's traditional layout for a watch companion target), and is built as an **embedded target inside `ios/SenseCAP_Weather.xcodeproj`** (no separate `.xcodeproj` of its own), so installing the iOS app also installs the watch app. It has no onboarding UI: the already-onboarded iOS app pushes SenseCAP credentials to it over WatchConnectivity on first pairing; once paired, it talks to SenseCAP/Open-Meteo directly like the others. It's also a reduced scope — one screen, no history charts, no NWS forecast screen. Full design: [ios/SenseCAP_Weather Watch App/README.md](ios/SenseCAP_Weather%20Watch%20App/README.md).
4. **Windows app** (`windows/`) — WPF (.NET 8), a from-scratch-but-line-for-line port of the macOS app's `Models`/`Networking`/`Formatting` modules, with the same duplicate-the-logic pattern (no shared code, no server) as every other target. Icons, secret storage, settings persistence, and location services each swap in the closest Windows framework equivalent (emoji instead of SF Symbols, Windows Credential Manager instead of Keychain, a small JSON file instead of UserDefaults, `Windows.Devices.Geolocation` instead of Core Location) — see [windows/README.md](windows/README.md)'s "Relationship to the macOS/iOS apps" for the full list and the WPF-specific theming quirks it needed to work around.
5. **Android app** (`android/`) — Kotlin/Jetpack Compose, a file-for-file port of the iOS app (`models/`/`networking/`/`formatting/`/`ui/` mirror iOS's `Models/`/`Networking/`/`Formatting/`/`Views/`), with the same duplicate-the-logic pattern. Unlike every other target it uses third-party libraries (see "Commands (Android implementation)" above). Platform swaps: Android Keystore (AES-GCM) for Keychain, SharedPreferences with the iOS `@AppStorage` key names, osmdroid/OpenStreetMap for MapKit, a Compose `Canvas` chart for Swift Charts, Jetpack Glance + WorkManager for WidgetKit, `esp-idf-provisioning-android` for ESPProvision (same Indicator pairing protocol). Full design: [android/README.md](android/README.md).
6. **SenseCAP Indicator firmware** (`seeed_studio/indicator/`) — an ESP-IDF/C/LVGL port of the iOS Dashboard onto Seeed's SenseCAP Indicator hardware (ESP32-S3 + RP2040 touchscreen display), same reduced-scope-satellite relationship to iOS that watchOS has: credentials arrive from a setup page on the device's own Wi-Fi network (opened with QR codes), by typing on its screen, or via a BLE pairing flow the iOS app initiates (iOS connects to the Indicator over Espressif's `wifi_provisioning`/protocomm BLE protocol and pushes Wi-Fi plus its saved SenseCAP credentials to it — see [seeed_studio/indicator/README.md](seeed_studio/indicator/README.md)'s "Credential provisioning" for why this needed new iOS-side code too, in `ios/SenseCAP_Weather/Networking/IndicatorProvisioningClient.swift`/`Views/AddIndicatorView.swift`). Depends on an external prerequisite outside this repo (Seeed's own board-support firmware, cloned as a sibling directory — see that README's "Toolchain"). Verified end-to-end on physical hardware.
7. **reTerminal E1002 firmware** (`seeed_studio/reterminal/`) — ESP-IDF/C for an e-paper display that spends its time on battery in deep sleep. Each update fills one `snapshot_t` kept in RTC memory, and the pages are drawn from it alone, with no LVGL. Credentials arrive from a setup page on the device's own Wi-Fi network, or over the Indicator's BLE pairing protocol, plus a `sensecap-prefs` message with the phone's display settings, sent only to devices named `PROV_E1002_…` (`DevicePreferencesMessage.swift`/`.kt`). Full design: [seeed_studio/reterminal/README.md](seeed_studio/reterminal/README.md). `seeed_studio/xiao75/` builds the same firmware for Seeed's TRMNL 7.5" (OG) DIY Kit, a second board for this target rather than an eighth platform: [seeed_studio/xiao75/README.md](seeed_studio/xiao75/README.md). `seeed_studio/xiao29/` is a third: [seeed_studio/xiao29/README.md](seeed_studio/xiao29/README.md).

Separately from those platform targets, `daemons/` holds Ubuntu 26 Server background services with no UI of their own: the SenseCAP Poller polls SenseCAP on a schedule and writes the latest reading to a well-known file (`/var/tmp/SenseCAP.data`), and eight publisher daemons watch that file and forward it to third-party weather aggregators — the Weather Underground Publisher via the PWS Upload Protocol, the CWOP Publisher to the Citizen Weather Observer Program over APRS-IS, the PWSWeather Publisher via PWSWeather's WU-compatible upload, the Windy Publisher via the Windy Stations API v2, and the Weathercloud, OpenWeatherMap and AWEKAS Publishers via their own upload APIs — plus an MQTT Publisher that puts the station into Home Assistant via MQTT discovery — while a notifier daemon watches it too and sends ntfy alerts about the station's health — a producer/consumer split via a shared file on one host, not a client of any of the platform targets above. Further weather-aggregator pusher daemons, if any, would follow the same pattern alongside them under `daemons/publishers/`. Full design: [daemons/README.md](daemons/README.md). Each of `daemons/`, `daemons/include/`, `daemons/poller/`, and each `daemons/publishers/*/` directory also has its own `REQUIREMENTS.md` alongside its `README.md`, spelling out binding constraints (logging format/rotation/retention, installer behavior, etc.) that changes to that daemon need to keep satisfying.

## Requirements driving the design

- Raw data is pulled from the SenseCAP portal via the SenseCAP HTTP APIs (the exceptions: `current_weather.py`'s forecast section and Air Quality tile, and their iOS/macOS/watchOS/Windows/Android equivalents, which by necessity come from the National Weather Service and Open-Meteo respectively; the NWS alert banners on the web page and the iOS/macOS/watchOS/Windows/Android dashboards, from the National Weather Service's `/alerts/active`, with the same filtering/ordering rules on every platform — see `apache/README.md`'s "NWS alerts"; and the Radar card's map frames, from RainViewer's free public API; the *location* they use, however, is itself pulled from SenseCAP). A narrower, still-SenseCAP-only exception: the Rain Accumulation measurement (`4213`) — a running total since the station was last reset, not scoped to any window — is shown everywhere as a *computed* rolling 24-hour total derived from SenseCAP's own recent history for that measurement (summing only the non-negative increase between consecutive readings, so a mid-window station reset can't be read as negative rainfall), not the single raw since-reset value SenseCAP itself reports for it; see `apache/README.md`'s "Rain Accumulation" section and the equivalent section in each native app's README (`ios/`, `macos/`, `ios/SenseCAP_Weather Watch App/`, `windows/`, `android/`, `seeed_studio/indicator/`) for the platform-specific mechanics. The history charts behind that measurement don't plot the raw series either: each of their points is the rain that fell in the 24 hours ending at it, so the newest point equals the figure on the tile the chart was opened from (the watchOS app has no charts, so this applies everywhere but there). Those charts also show a "Total for period shown", the rain that fell across exactly what's on screen (the whole range or the zoomed-in window, recomputed on every zoom/scroll). It's measured from the raw readings (or, on Apache/Indicator, a running cumulative returned alongside the points), because the overlapping trailing-24h points can't be added up to give it. `view_latest_telemetry_data.py`/`list_telemetry_data.py` are unaffected — they remain byte-for-byte SenseCAP passthroughs; this only changes what the human-readable pages/app UIs display.
- Data is displayed in JSON format.
- All HTTP APIs documented at https://sensecap-docs.seeed.cc/device_data.html are to be implemented.
- An application ID and API key are read from a config file (do not hardcode credentials).
- Every user-facing platform is translated into French, German, Spanish, Italian, Dutch, Brazilian Portuguese and European Portuguese, picked from the system language (no in-app picker) with English as the fallback; strings are keyed by their English text everywhere, so a missing translation shows in English. Where the translations live: `ios/Localization/*.xcstrings` (iOS, watch, both widget extensions) and `macos/Localization/*.xcstrings` (String Catalogs); `windows/SenseCAP_Weather/Resources/Strings*.resx` (`Support/Loc.cs`); `android/app/src/main/res/values-{fr,de,es,it,nl,pt-rBR,pt-rPT}/strings.xml` (Android needs resource *names*, derived from the English text, with the English in `values/`); `apache/cgi-bin/_translations.py` (`_i18n.py`, language from `Accept-Language`); `seeed_studio/shared/weather_core/format/i18n_strings.c` (`format/i18n.h`, language sent by the iOS app at BLE pairing, accented glyphs from `seeed_studio/indicator/main/fonts/`; the reTerminal shares this table, and alone also has Simplified Chinese, in `seeed_studio/shared/weather_core/format/i18n_strings_zh.c`: add every string there too, then run `seeed_studio/shared/epaper_app/tools/gen_fonts.py`). When adding a user-visible string on any platform, add its translations in all seven languages there too. NWS forecast/alert text, `ESP_LOG` output, the daemons, and the JSON passthrough endpoints stay English. Each platform README's "Translations" section has the details.
