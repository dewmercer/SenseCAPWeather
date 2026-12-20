# Forecast Model Setting Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Let the user pick which Open-Meteo weather model supplies forecasts (default Automatic = today's NWS-then-Open-Meteo behaviour), on iOS, macOS, Windows and Android, without affecting NWS alerts.

**Architecture:** A `ForecastModel` value (Automatic or an Open-Meteo model id) is persisted as a settings string under the key `forecastModel`. `OpenMeteoForecastClient` gains an optional `models` query parameter. `ForecastService` takes the model per call: Automatic keeps NWS-first with fallback; a named model calls Open-Meteo only, with no NWS attempt and no fallback. Alerts go through `NWSAlertsClient`, which this change never touches.

**Tech Stack:** Swift/SwiftUI (iOS, macOS), C#/WPF (Windows), Kotlin/Compose (Android). No new dependencies.

**Spec:** `docs/superpowers/specs/2026-12-20-forecast-model-design.md`

## Global Constraints

- Settings key name is `forecastModel` on every platform, raw string values: `automatic`, `best_match`, `ecmwf_ifs025`, `gfs_seamless`, `icon_seamless`, `gem_seamless`, `meteofrance_seamless`, `ukmo_seamless`, `jma_seamless`. Before coding, confirm these ids against https://open-meteo.com/en/docs; if one is gone, drop it on all platforms.
- An unknown or missing stored value reads as `automatic`.
- Display names are proper names, not translated: Automatic (NWS, then Open-Meteo), Open-Meteo Best Match, ECMWF IFS, NOAA GFS, DWD ICON, Environment Canada GEM, Météo-France, UK Met Office, JMA. Only "Automatic …", the setting title "Forecast source" and the caption "Model: %@" are translated, into fr, de, es, it, nl, pt-BR, pt-PT.
- Each platform's own copy of the logic (no shared code). iOS and macOS stay file-for-file identical apart from the differences CLAUDE.md already lists.
- New files start with the repo-relative path comment, a Purpose comment, copyright and SPDX lines; every function, constant and static carries a doc comment with args, returns and valid ranges (user's global rules).
- Alerts (`NWSAlertsClient`, `NWSAlert`, alert banners) are not modified.
- Do not commit unless the user asks; each task ends with a verification, not a commit.

## Review Focus

- A named model is chosen and Open-Meteo fails: the error surfaces; the service must not silently fall back to NWS.
- A named model is chosen for a US location: no request reaches NWS forecast endpoints (test asserts zero NWS hits).
- Stored value is garbage or from a removed model: reads as Automatic, no crash.
- User changes the setting while a forecast screen is open: the screen refetches with the new model (no stale forecast under a new caption).
- Cancellation while a named-model fetch is in flight propagates as cancellation, not as a failure message.
- Alerts still load with a named model selected (alerts client untouched; verified by running the existing alerts tests and by a dashboard check).

---

### Task 1: Apple core — model type, client parameter, service routing (iOS)

**Files:**
- Create: `ios/SenseCAP_Weather/Models/ForecastModel.swift`
- Modify: `ios/SenseCAP_Weather/Networking/OpenMeteoForecastClient.swift`, `ios/SenseCAP_Weather/Networking/ForecastService.swift`
- Test: `ios/SenseCAP_WeatherTests/Models/ForecastModelTests.swift` (new), `ios/SenseCAP_WeatherTests/Networking/OpenMeteoForecastClientTests.swift`, `ios/SenseCAP_WeatherTests/Networking/ForecastServiceTests.swift`

**Interfaces:**
- Produces:
  - `enum ForecastModel: String, CaseIterable, Identifiable` with cases `automatic, bestMatch, ecmwf, gfs, icon, gem, meteoFrance, ukmo, jma`; `var openMeteoID: String?` (nil for `.automatic`); `var displayName: String`; `static let storageKey = "forecastModel"`; `static func fromStorage(_ raw: String) -> ForecastModel` (unknown → `.automatic`); `var storageValue: String`.
  - `OpenMeteoForecastClient.fetchHourly(latitude:longitude:hours:model: String? = nil)` and `fetchDaily(latitude:longitude:days:model: String? = nil)`; when `model` is non-nil the request carries `models=<id>`.
  - `ForecastService.fetchHourly(latitude:longitude:hours:model: ForecastModel = .automatic)` and `fetchDaily(…days:model:)`.

- [ ] **Step 1: Write failing tests.** `ForecastModelTests`: `testUnknownStoredValueIsAutomatic`, `testRoundTripEveryCase`, `testAutomaticHasNoOpenMeteoID`. `OpenMeteoForecastClientTests`: `testModelParameterAddedWhenGiven` (captured URL contains `models=ecmwf_ifs025`) and `testNoModelParameterByDefault`. `ForecastServiceTests`: `testNamedModelSkipsNWS` (stub records hosts; zero `api.weather.gov` requests), `testNamedModelFailureDoesNotFallBackToNWS` (Open-Meteo stubbed 500 → throws, still zero NWS requests), `testAutomaticUnchanged` (existing fallback tests keep passing), `testNamedModelCancellationPropagates`.
- [ ] **Step 2: Run** `xcodebuild … -scheme SenseCAP_Weather -destination 'platform=iOS Simulator,name=iPhone 12,OS=26.5' -derivedDataPath <scratchpad dir> test` (see CLAUDE.md). Expected: new tests fail to compile or fail.
- [ ] **Step 3: Implement** `ForecastModel` as above; add the optional `model` argument to both client methods by adding `"models": id` to the existing `query` dictionary passed to `fetch(query:)`; in `ForecastService`, `model != .automatic` → call `openMeteoClient` directly with `model.openMeteoID`, rethrow everything (including `CancellationError`); `.automatic` → existing code path unchanged.
- [ ] **Step 4: Re-run the same command.** Expected: all tests PASS, including the pre-existing forecast and alerts tests.

### Task 2: Apple UI — setting, wiring, caption, translations (iOS)

**Files:**
- Modify: `ios/SenseCAP_Weather/Views/SettingsView.swift`, `ios/SenseCAP_Weather/Views/ForecastView.swift`, `ios/SenseCAP_Weather/Views/LocalForecastView.swift`, `ios/Localization/*.xcstrings`

**Interfaces:**
- Consumes: Task 1 `ForecastModel`, `ForecastService` `model:` argument.
- Produces: a "Forecast source" `Picker` in Settings and a "Model: <name>" caption under the forecast header when the model is not `.automatic`.

- [ ] **Step 1:** In `SettingsView.swift`, add `@AppStorage(ForecastModel.storageKey) private var forecastModelRaw = ForecastModel.automatic.storageValue` and a `Section("Forecast source")` with a `Picker` over `ForecastModel.allCases`, wired the same way as the existing Temperature/Pressure sections.
- [ ] **Step 2:** In both forecast views, read the same `@AppStorage`, pass `ForecastModel.fromStorage(raw)` to every `forecastService` call, and make the existing `.task` use `.task(id: forecastModelRaw)` so a changed setting refetches. Show the caption only when the model is not `.automatic`.
- [ ] **Step 3:** Add translations for "Forecast source", "Automatic (NWS, then Open-Meteo)" and "Model: %@" to every iOS `.xcstrings` language file (fr, de, es, it, nl, pt-BR, pt-PT).
- [ ] **Step 4: Verify:** the Task 1 test command passes; then run the app in the iPhone 12 simulator, pick ECMWF IFS, and confirm the Forecast screen shows the caption and still shows NWS alert banners (if any are active, or confirm `NWSAlertsClient` is still invoked via the existing alerts tests).

### Task 3: macOS port

**Files:** the macOS counterparts of every file in Tasks 1–2 under `macos/` (`Models/ForecastModel.swift`, the two Networking files, `Views/SettingsView.swift`, `Views/ForecastView.swift`, `Views/LocalForecastView.swift`, `Localization/*.xcstrings`, and the same three test files).

- [ ] **Step 1:** Copy the iOS files from Tasks 1–2 unchanged except where the macOS originals already differ (settings layout is a macOS `Form`/window, not a navigation `List`; follow the existing Temperature picker there).
- [ ] **Step 2: Verify:** `diff` the Models/Networking files against iOS (must be identical); run `xcodebuild -project macos/SenseCAP_Weather.xcodeproj -scheme SenseCAP_Weather -sdk macosx -derivedDataPath <scratchpad dir> test`. Expected: PASS.

### Task 4: Windows

**Files:**
- Create: `windows/SenseCAP_Weather/Models/ForecastModel.cs`
- Modify: `windows/SenseCAP_Weather/Networking/OpenMeteoForecastClient.cs`, `Networking/ForecastService.cs`, `Models/AppSettings.cs`, `Views/SettingsWindow.xaml(.cs)`, `Views/ForecastView.xaml(.cs)`, `Views/LocalForecastView.xaml(.cs)`, `Resources/Strings*.resx`
- Test: `windows/SenseCAP_WeatherTests/Models/ForecastModelTests.cs` (new), `Networking/OpenMeteoForecastClientTests.cs`, `Networking/ForecastServiceTests.cs`

**Interfaces:** same shape as Task 1: `enum ForecastModel`, `ForecastModelExtensions.OpenMeteoId(this ForecastModel) : string?`, `DisplayName`, `FromStorage(string?)`, `ToStorage()`; `FetchHourlyAsync(…, ForecastModel model = ForecastModel.Automatic, CancellationToken = default)` (same for daily); client methods take `string? model = null`.

- [ ] **Step 1:** Write the tests mirroring Task 1's names (`UnknownStoredValueIsAutomatic`, `NamedModelSkipsNws`, `NamedModelFailureDoesNotFallBackToNws`, `ModelParameterAddedWhenGiven`, `NamedModelCancellationPropagates`) using the existing `ForecastServiceTests` HTTP stub.
- [ ] **Step 2:** `dotnet build windows/SenseCAP_Weather/SenseCAP_Weather.csproj -p:EnableWindowsTargeting=true` (tests build here but only run on Windows). Expected before implementing: compile errors; after: build succeeds.
- [ ] **Step 3:** Implement as in Task 1 (add `models` to the `query` dictionary in `FetchAsync`); add `ForecastModel` to `AppSettings` like the temperature unit; add a ComboBox to the settings window bound the same way as the unit pickers; forecast views pass the setting and reload on change; show the caption when not Automatic.
- [ ] **Step 4:** Add the three strings to `Strings.resx` and all seven translated `.resx` files.
- [ ] **Step 5: Verify:** the Step 2 build succeeds. Note in the hand-off that the Windows tests could not run on this Mac.

### Task 5: Android

**Files:**
- Create: `android/app/src/main/java/org/davemercer/sensecapweather/models/ForecastModel.kt`
- Modify: `networking/OpenMeteoForecastClient.kt`, `networking/ForecastService.kt`, `models/Settings.kt`, `ui/SettingsScreens.kt`, `ui/ForecastScreens.kt`, `android/app/src/main/res/values/strings.xml` and the seven `values-*/strings.xml`
- Test: `android/app/src/test/java/org/davemercer/sensecapweather/networking/ForecastClientsTest.kt`, new `models/ForecastModelTest.kt`

**Interfaces:** `enum class ForecastModel(val storageValue: String, val openMeteoId: String?)` with `companion fun fromStorage(String?): ForecastModel`; `SettingsRepository.forecastModel: StateFlow<ForecastModel>` and `setForecastModel(ForecastModel)` under key `forecastModel`; `ForecastService.fetchHourly(lat, lon, hours = 24, model: ForecastModel = ForecastModel.AUTOMATIC)` (same for daily); client methods take `model: String? = null`.

- [ ] **Step 1:** Write failing tests in the Task 1 style (`namedModelSkipsNws`, `namedModelFailureDoesNotFallBackToNws`, `modelParameterAddedWhenGiven`, `unknownStoredValueIsAutomatic`, cancellation propagates) using the existing mock server in `ForecastClientsTest`.
- [ ] **Step 2:** `export JAVA_HOME="/Applications/Android Studio.app/Contents/jbr/Contents/Home"; cd android && ./gradlew testDebugUnitTest`. Expected: new tests fail.
- [ ] **Step 3:** Implement as in Task 1 (the client's private `get(latitude, longitude, extra)` gains the `models` parameter); settings setter mirrors the unit-setting pattern in `SettingsRepository`; settings screen gets a radio/list picker like the existing unit pickers; `ForecastScreens.kt` collects `forecastModel` and relaunches its load effect keyed on it; caption when not AUTOMATIC.
- [ ] **Step 4:** Add the three strings to `values/strings.xml` and all seven `values-*/strings.xml`.
- [ ] **Step 5: Verify:** `./gradlew testDebugUnitTest` passes (includes `TranslationsTest`), then `./gradlew assembleRelease` succeeds.

### Task 6: Docs and release notes

**Files:** `docs/DESIGN.md` ("Forecast" section), `ios/README.md`, `macos/README.md`, `windows/README.md`, `android/README.md`, `USING.md`, `scripts/release/notes/v1.2.0.md`

- [ ] **Step 1:** Update the DESIGN.md Forecast bullets: Automatic vs named model, the no-fallback rule, alerts unaffected, key name `forecastModel`. Add a short "Forecast source" note to each platform README's settings/translations sections and to USING.md.
- [ ] **Step 2:** In `scripts/release/notes/v1.2.0.md`, replace the first "(nothing yet)" under "What's new" with: **Choose your forecast source.** A new **Forecast source** setting lets you pick a weather model (ECMWF, NOAA GFS, DWD ICON and others) for forecasts; Automatic keeps the current behaviour. NWS alerts still appear whatever you choose. Available on iPhone, iPad, Mac, Windows and Android.
- [ ] **Step 3: Verify:** `git diff --stat` lists only the files above; run `python3 -m unittest discover -s apache/tests` to confirm Apache is unchanged and passing.
