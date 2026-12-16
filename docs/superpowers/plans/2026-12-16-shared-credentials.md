# Shared Credentials Across Apple Devices Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Let the iOS and Mac apps share SenseCAP sign-in credentials through
iCloud Keychain, offered at sign-in, reusable on a fresh launch, and switchable
in Settings.

**Architecture:** A single synchronizable keychain item holds a JSON blob of
`Credentials`. `CredentialsStore` keeps its existing local storage and talks to
the shared item through a small protocol, so its logic is unit-tested with a
fake. The views (iOS and Mac, which mirror each other) add a switch to the
sign-in form, a "Use saved station?" screen, a Settings switch and a two-way
reset.

**Tech Stack:** Swift 6, SwiftUI, Security framework (Keychain Services),
XCTest, XcodeGen. No third-party code.

**Spec:** `docs/superpowers/specs/2026-12-16-shared-credentials-design.md`

## Global Constraints

- Apple platforms only: iOS/iPadOS app and Mac app. The watch, widgets, Windows, Android, Indicator and Apache are unchanged.
- iOS and Mac `Models/` files stay identical, apart from the existing documented differences (CLAUDE.md): `KeychainStore.swift`, `Credentials.swift` and the new `SharedCredentialsStore.swift` must be byte-identical between `ios/SenseCAP_Weather/Models/` and `macos/SenseCAP_Weather/Models/`, except `Credentials.swift`'s existing one-line doc-comment difference.
- Shared item: generic password, service `org.davemercer.sensecapweather.credentials` (the existing `KeychainStore.service`), account `sharedCredentials`, `kSecAttrSynchronizable = true`, access group `439DFSB44F.org.davemercer.sensecapweather.shared`, `kSecUseDataProtectionKeychain = true`.
- Local storage is unchanged: EUI in UserDefaults `deviceEUI`, ID/key in the non-synced keychain.
- Sharing preference: UserDefaults key `shareCredentialsAcrossDevices`, default `true`.
- Every new user-visible string is added to `ios/Localization/Localizable.xcstrings` and `macos/Localization/Localizable.xcstrings` with `fr`, `de`, `es`, `it`, `nl`, `pt-BR`, `pt-PT` translations, state `translated`, keyed by the English text.
- Code comments follow the user's standard: every new file starts with its repo-relative path, a `Purpose:` comment, `Copyright (c) 2026 David Mercer` and `SPDX-License-Identifier: MIT`. Every function documents its purpose, parameters, return value and ranges, and every constant/static says what it is.
- `xcodebuild` always gets `-derivedDataPath /private/tmp/claude-501/s/990827644678/scratchpad/dd-<platform>`. iOS uses `-scheme SenseCAP_Weather` with a `-destination`, never `-sdk`/`-target`. iOS tests run on `platform=iOS Simulator,name=iPhone 12,OS=26.5`.
- No `git commit` until the user asks for one. Each task ends at a checkpoint, not a commit.
- After editing either `project.yml`, regenerate with `xcodegen generate` in that directory.

## Review Focus

1. **iCloud Keychain off, or the shared write fails** (e.g. `errSecMissingEntitlement` on a mis-signed Mac build): sign-in must still succeed and save locally. The failure is only logged. Test: `CredentialsStoreSharingTests.testSaveStillSavesLocallyWhenSharedWriteFails` (Task 3).
2. **Shared blob unreadable** (truncated, older/other format, missing a field, blank values): treat it as no shared credentials. Don't crash, and don't show the offer. Tests: `SharedCredentialsStoreTests.testDecodeRejectsMalformedData` and `testDecodeRejectsBlankFields` (Task 2).
3. **Shared credentials that no longer work:** "Use These" must not reach the dashboard. The form opens with the error. Checked by hand in Task 4, step 6, because the view's network call isn't unit-tested.
4. **Local credentials present and a shared copy exists:** no offer is shown, and the app goes straight to the dashboard. Test: `CredentialsStoreSharingTests.testNoOfferWhenLocalCredentialsExist` (Task 3).
5. **Sign-in with sharing switched off while an older shared copy exists:** the old shared copy is left alone, not overwritten, and the preference is stored as off. Test: `CredentialsStoreSharingTests.testSaveWithoutSharingLeavesSharedCopyAlone` (Task 3).

---

### Task 1: Shared keychain access on both platforms (Mac signing spike)

Proves the risky part first. If the Mac can't write a synchronizable item
under a provisioning profile, stop and report to the user before Task 2.

**Files:**
- Modify: `ios/SenseCAP_Weather/Models/KeychainStore.swift`, `macos/SenseCAP_Weather/Models/KeychainStore.swift` (identical)
- Modify: `macos/project.yml` (app target entitlements, and the comment above them)
- Test: `ios/SenseCAP_WeatherTests/Models/KeychainStoreTests.swift`, `macos/SenseCAP_WeatherTests/Models/KeychainStoreTests.swift`

**Interfaces:**
- Produces:
  - `KeychainStore.sharedAccessGroup: String` = `"439DFSB44F.org.davemercer.sensecapweather.shared"`.
  - `KeychainStore.setShared(_ data: Data, forKey key: String) -> Bool` (true on success).
  - `KeychainStore.getShared(forKey key: String) -> Data?`.
  - `KeychainStore.deleteShared(forKey key: String)`.
  - All three use the synchronizable query in Global Constraints. The existing local `set`/`get`/`delete` don't change.

- [ ] **Step 1: Write the failing tests** in both `KeychainStoreTests.swift`, using test key `org.davemercer.sensecapweather.tests.shared-key`, deleted in `tearDown` via `deleteShared`:
  - `testSharedSetThenGetRoundTrips`: `XCTAssertTrue(KeychainStore.setShared(Data("blob".utf8), forKey: k))`, then `XCTAssertEqual(KeychainStore.getShared(forKey: k), Data("blob".utf8))`.
  - `testSharedSetOverwrites`: set `"a"` then `"b"`, and get returns `"b"`.
  - `testSharedDeleteRemoves`: get returns nil after delete.
  - `testSharedAndLocalItemsAreSeparate`: `KeychainStore.set("local", forKey: k)` and `setShared(Data("shared".utf8), forKey: k)`. Then `get(forKey: k) == "local"` and `getShared(forKey: k) == Data("shared".utf8)`. Clean up the local key in this test.
- [ ] **Step 2: Run the iOS tests to see them fail to compile**
  Run: `xcodebuild -project ios/SenseCAP_Weather.xcodeproj -scheme SenseCAP_Weather -destination 'platform=iOS Simulator,name=iPhone 12,OS=26.5' -derivedDataPath /private/tmp/claude-501/s/990827644678/scratchpad/dd-ios test -only-testing:SenseCAP_WeatherTests/KeychainStoreTests`
  Expected: fails with "has no member 'setShared'".
- [ ] **Step 3: Implement the three shared functions** in `KeychainStore.swift` (iOS, then copy to Mac).
  - Use a private `sharedQuery(forKey:)` that adds `kSecAttrSynchronizable: true`, `kSecAttrAccessGroup: sharedAccessGroup` and `kSecUseDataProtectionKeychain: true` to the base query.
  - Update when found, else add, as `set` does.
  - Return `status == errSecSuccess`. On failure, log the `OSStatus` with `os.Logger` (subsystem `org.davemercer.sensecapweather`, category `keychain`).
- [ ] **Step 4: Run the iOS tests**
  Same command. Expected: `KeychainStoreTests` all pass (9 tests).
- [ ] **Step 5: Give the Mac app the shared keychain group.**
  - In `macos/project.yml`, add `keychain-access-groups: [$(AppIdentifierPrefix)org.davemercer.sensecapweather.shared]` to the app target's entitlement properties.
  - Rewrite the comment above them to say the app now carries a profile-backed keychain group for iCloud Keychain sharing.
  - Run `cd macos && xcodegen generate`.
- [ ] **Step 6: Run the Mac tests with automatic provisioning**
  Run: `xcodebuild -project macos/SenseCAP_Weather.xcodeproj -scheme SenseCAP_Weather -sdk macosx -derivedDataPath /private/tmp/claude-501/s/990827644678/scratchpad/dd-mac -allowProvisioningUpdates test -only-testing:SenseCAP_WeatherTests/KeychainStoreTests`
  Expected: all pass.
  - If the build fails to sign, or the shared tests fail with -34018, stop and report the exact error to the user. The spec makes the Mac's part conditional on this spike.
- [ ] **Step 7: Check the Developer ID export.**
  - Run `security cms -D -i` on the embedded profile of a Developer ID export: `xcodebuild -exportArchive` with `macos/ExportOptions-DeveloperID.plist` and `-allowProvisioningUpdates`, after an archive to the scratchpad.
  - Confirm the profile lists `keychain-access-groups`. Record the result (works / needs the feature hidden in that build) for Task 6's README text.
  - If it doesn't, add a `SHARED_CREDENTIALS_ENABLED` Swift flag only to the Developer ID path, and report it to the user before going on.
- [ ] **Step 8: Checkpoint.** Show the user the spike result. No commit.

### Task 2: SharedCredentialsStore (the blob and its live store)

**Files:**
- Modify: `ios/SenseCAP_Weather/Models/Credentials.swift`, `macos/...` (add `Codable` to `Credentials`)
- Create: `ios/SenseCAP_Weather/Models/SharedCredentialsStore.swift`, `macos/SenseCAP_Weather/Models/SharedCredentialsStore.swift` (identical)
- Test: `ios/SenseCAP_WeatherTests/Models/SharedCredentialsStoreTests.swift`, `macos/SenseCAP_WeatherTests/Models/SharedCredentialsStoreTests.swift`
- Modify: `macos/project.yml`/`ios/project.yml` only if sources aren't picked up by directory. Check, then regenerate.

**Interfaces:**
- Consumes: Task 1's `KeychainStore.setShared/getShared/deleteShared`.
- Produces:
  - `protocol SharedCredentialsStoring: AnyObject` with `func load() -> Credentials?`, `@discardableResult func save(_ credentials: Credentials) -> Bool` and `func delete()`.
  - `final class KeychainSharedCredentialsStore: SharedCredentialsStoring`, with `init(account: String = "sharedCredentials")`.
  - `enum SharedCredentialsCoding` with `static func encode(_ credentials: Credentials) -> Data` and `static func decode(_ data: Data) -> Credentials?`. The JSON keys are `deviceEUI`, `apiID` and `apiKey`. Decode returns nil on malformed JSON or if any field is blank after trimming whitespace.

- [ ] **Step 1: Write the failing tests** (account `org.davemercer.sensecapweather.tests.sharedCredentials`, deleted in `setUp`/`tearDown`):
  - `testEncodeDecodeRoundTrips`: `decode(encode(c)) == c` for `Credentials(deviceEUI: "2CF7F1C0XXXXXXXX", apiID: "ID", apiKey: "KEY")`.
  - `testDecodeRejectsMalformedData`: `decode(Data("not json".utf8))`, `decode(Data("{\"deviceEUI\":\"X\"}".utf8))` and `decode(Data())` are all nil.
  - `testDecodeRejectsBlankFields`: a blob whose `apiKey` is `"  "` decodes to nil.
  - `testLiveStoreSaveLoadDelete`: `XCTAssertTrue(store.save(c))`, `store.load() == c`, then `store.delete()` and `store.load() == nil`.
  - `testLiveStoreLoadIgnoresGarbage`: `KeychainStore.setShared(Data("garbage".utf8), forKey: account)`, then `store.load() == nil`.
- [ ] **Step 2: Run them to see them fail**
  Run the Task 1 iOS command with `-only-testing:SenseCAP_WeatherTests/SharedCredentialsStoreTests`. Expected: compile failure, because `SharedCredentialsCoding` is missing.
- [ ] **Step 3: Implement.**
  - Make `Credentials` `Codable`.
  - Write `SharedCredentialsStore.swift` per the Interfaces block. The live store calls `KeychainStore` and the coding helpers.
- [ ] **Step 4: Run iOS, then Mac** (Task 1's Mac command with `-only-testing:SenseCAP_WeatherTests/SharedCredentialsStoreTests`). Expected: 5 pass on each.
- [ ] **Step 5: Checkpoint.** `diff` the iOS and Mac `SharedCredentialsStore.swift` (no output) and `Credentials.swift` (only the known comment line).

### Task 3: CredentialsStore sharing logic

**Files:**
- Modify: `ios/SenseCAP_Weather/Models/Credentials.swift`, `macos/...` (identical change)
- Test: `ios/SenseCAP_WeatherTests/Models/CredentialsStoreSharingTests.swift`, `macos/SenseCAP_WeatherTests/Models/CredentialsStoreSharingTests.swift`; `ios/SenseCAP_WeatherTests/Support/FakeSharedCredentialsStore.swift`, `macos/...` (test-only fake)

**Interfaces:**
- Consumes: `SharedCredentialsStoring`, `KeychainSharedCredentialsStore` (Task 2).
- Produces on `CredentialsStore`:
  - `init(shared: SharedCredentialsStoring = KeychainSharedCredentialsStore(), defaults: UserDefaults = .standard)`. The existing `init()` call sites keep compiling through the defaults.
  - `var sharesAcrossDevices: Bool` (read-only; backed by `shareCredentialsAcrossDevices`, default true).
  - `func save(_ credentials: Credentials, share: Bool)`:
    - saves locally as today;
    - stores `share` as the preference;
    - if `share`, writes the shared copy;
    - a failed shared write is ignored after logging.
  - `var sharedOffer: Credentials?`: the shared credentials only when `credentials == nil`, else nil. It's read fresh from the store on each access.
  - `func setSharing(_ on: Bool)`: stores the preference. If on and `credentials != nil`, saves the shared copy; if off, deletes the shared copy.
  - `func clear(removingShared: Bool)`: today's `clear()`, plus `shared.delete()` when `removingShared`. Remove the old `clear()` and update its callers in Task 5.
  - `var hasSharedCopy: Bool`: `shared.load() != nil`.
  - Keep `save(_:)` with no `share:` as `save(credentials, share: sharesAcrossDevices)`, so the watch-free paths still compile.
  - `FakeSharedCredentialsStore`: in-memory `stored: Credentials?`, `failSaves: Bool`, and `saveCount`/`deleteCount` counters.
- ScreenshotMode's preview tour isn't in this codebase (it was reverted), so there's no special case.

- [ ] **Step 1: Write the failing tests.**
  - Each test uses `UserDefaults(suiteName: "CredentialsStoreSharingTests")!`, cleared in `setUp`/`tearDown`, and a fresh fake.
  - Local items go through the real keychain as today, so clear them in `tearDown` with `store.clear(removingShared: false)`.
  - The tests:
    - `testSharingDefaultsToOn`: `XCTAssertTrue(store.sharesAcrossDevices)`.
    - `testSaveWithSharingWritesSharedCopy`: `save(c, share: true)` gives `fake.stored == c`.
    - `testSaveWithoutSharingLeavesSharedCopyAlone`: with `fake.stored = old`, `save(c, share: false)` gives `fake.stored == old`, `fake.saveCount == 0` and `sharesAcrossDevices == false`.
    - `testSaveStillSavesLocallyWhenSharedWriteFails`: with `fake.failSaves = true`, `save(c, share: true)` gives `store.credentials == c`, and a new `CredentialsStore(shared: fake, defaults: d).credentials == c`.
    - `testOfferShownWhenOnlySharedExists`: with `fake.stored = c` and no local credentials, `store.sharedOffer == c`.
    - `testNoOfferWhenLocalCredentialsExist`: after `save(local, share: false)` and `fake.stored = other`, `store.sharedOffer == nil`.
    - `testTurningSharingOffDeletesSharedCopy`: after `save(c, share: true)` and `setSharing(false)`, `fake.stored == nil` and `sharesAcrossDevices == false`.
    - `testTurningSharingOnSharesCurrentCredentials`: after `save(c, share: false)` and `setSharing(true)`, `fake.stored == c`.
    - `testClearKeepingSharedCopy`: after `save(c, share: true)` and `clear(removingShared: false)`, `store.credentials == nil`, `fake.stored == c` and `store.sharedOffer == c`.
    - `testClearRemovingSharedCopy`: after `save(c, share: true)` and `clear(removingShared: true)`, `fake.stored == nil`.
- [ ] **Step 2: Run to see the failures** (Task 1 iOS command, `-only-testing:SenseCAP_WeatherTests/CredentialsStoreSharingTests`). Expected: compile failure on `init(shared:defaults:)`.
- [ ] **Step 3: Implement** per the Interfaces block. `load()` reads the device EUI from the injected `defaults`, not `.standard`.
- [ ] **Step 4: Run the full iOS and Mac test suites.**
  - iOS: Task 1 iOS command without `-only-testing`.
  - Mac: Task 1 Mac command without `-only-testing`.
  - Expected: everything passes, including the existing `CredentialsTests`.
- [ ] **Step 5: Checkpoint.** `diff` the iOS/Mac `Credentials.swift` (only the known comment line).

### Task 4: Sign-in form switch and the "Use saved station?" screen

**Files:**
- Create: `ios/SenseCAP_Weather/Views/SharedCredentialsOfferView.swift`, `macos/SenseCAP_Weather/Views/SharedCredentialsOfferView.swift`
- Modify: `ios/SenseCAP_Weather/Views/OnboardingView.swift`, `macos/SenseCAP_Weather/Views/OnboardingView.swift`
- Modify: `ios/Localization/Localizable.xcstrings`, `macos/Localization/Localizable.xcstrings`

**Interfaces:**
- Consumes: `CredentialsStore.sharedOffer`, `save(_:share:)` and `sharesAcrossDevices` (Task 3); `SenseCAPClient(credentials:).fetchLatestReadings()` (existing).
- Produces: `struct SharedCredentialsOfferView: View` with `init(credentials: Credentials, isVerifying: Bool, onUse: @escaping () -> Void, onEnterDifferent: @escaping () -> Void)`.

Exact English copy (spec):
- Form switch: `Share with my other devices`. Its footer: `Uses iCloud Keychain. Your API key stays end-to-end encrypted.`
- Offer screen:
  - title `Use saved station?`;
  - body `Your other devices shared the credentials for station %@.` (the EUI);
  - buttons `Use These` and `Enter Different Credentials`.
- Failed reuse, shown above the form: `The shared credentials didn't work. Enter new ones below.`, followed by the error text on its own line.

- [ ] **Step 1: Add the offer state to OnboardingView** (iOS):
  - `@State private var offer: Credentials?`, set once in `.onAppear` from `credentialsStore.sharedOffer`;
  - `@State private var shareAcrossDevices = true`, initialised from `credentialsStore.sharesAcrossDevices` in `.onAppear`.
  - `body`:
    - if `offer` is non-nil, show `SharedCredentialsOfferView`;
    - otherwise the existing guide-then-form.
  - "Use These":
    - runs the same live check as `verifyAndSave` on the offered credentials;
    - on success, calls `credentialsStore.save(offered, share: true)`;
    - on failure, sets `offer = nil`, `hasSeenSetupGuide = true`, and `errorMessage` to the failed-reuse copy plus the error.
  - "Enter Different Credentials" sets `offer = nil`.
- [ ] **Step 2: Add the switch** as its own form section between the credentials section and the error/button sections, with the footer copy. `verifyAndSave` calls `credentialsStore.save(trimmed, share: shareAcrossDevices)`.
- [ ] **Step 3: Write `SharedCredentialsOfferView`**:
  - a `cloud.fill`-style SF Symbol, the title, the body with the EUI in monospaced text;
  - "Use These" as the prominent button, showing a `ProgressView` when `isVerifying`;
  - "Enter Different Credentials" as a plain button.
  - Port both views to macOS. Mirror the existing iOS→Mac differences: `.formStyle(.grouped)`, the `.frame(minWidth: 420, minHeight: 480)`, and no `textInputAutocapitalization`.
- [ ] **Step 4: Add the strings and translations** for all seven languages to both catalogs.
- [ ] **Step 5: Build both.**
  - iOS: `xcodebuild ... -scheme SenseCAP_Weather -destination 'generic/platform=iOS Simulator' build`.
  - Mac: `xcodebuild -project macos/SenseCAP_Weather.xcodeproj -scheme SenseCAP_Weather -sdk macosx -allowProvisioningUpdates build`.
  - Expected: `BUILD SUCCEEDED`, with no new warnings in the touched files.
- [ ] **Step 6: Manual check on the iPhone 12 simulator.**
  - Install the Debug build fresh, sign in with the switch on, then "Change Device / Credentials" → keep the shared copy (Task 5). The offer screen appears showing the EUI.
  - "Use These" reaches the dashboard.
  - Repeat after corrupting the shared item, e.g. with a temporary debug call to `KeychainStore.setShared(Data("{\"deviceEUI\":\"2CF7F1C0XXXXXXXX\",\"apiID\":\"bad\",\"apiKey\":\"bad\"}".utf8), forKey: "sharedCredentials")`. "Use These" lands on the form with the failed-reuse message. Remove the debug call afterwards.
  - Don't type real credentials into any field during the check. Use the app's own saved credentials through the offer, or ask the user to sign in.
- [ ] **Step 7: Checkpoint.**

### Task 5: Settings switch and the two-way reset

**Files:**
- Modify: `ios/SenseCAP_Weather/Views/SettingsView.swift`, `macos/SenseCAP_Weather/Views/SettingsView.swift`
- Modify: `ios/SenseCAP_Weather/Views/DashboardView.swift`, `macos/SenseCAP_Weather/Views/DashboardView.swift` (the reset `confirmationDialog`)
- Modify: both `Localizable.xcstrings`

**Interfaces:**
- Consumes: `CredentialsStore.sharesAcrossDevices`, `setSharing(_:)`, `hasSharedCopy` and `clear(removingShared:)` (Task 3).

Exact English copy:
- Settings switch: `Share with my other devices`. Its footer: `Uses iCloud Keychain. Turning this off removes the shared copy; your other devices stay signed in.`
- Reset dialog: keep the existing message. Buttons:
  - `Reset This Device` → `clear(removingShared: false)`;
  - `Reset and Remove Shared Copy` → `clear(removingShared: true)`, shown only when `credentialsStore.hasSharedCopy`;
  - `Cancel`.
  - When there's no shared copy, the single destructive button stays `Reset`, as today.

- [ ] **Step 1:** In both `SettingsView`s, add a section above "Change Device / Credentials" with a `Toggle` bound through `Binding(get: { credentialsStore.sharesAcrossDevices }, set: { credentialsStore.setSharing($0) })` and the footer. `SettingsView` reads `CredentialsStore` from the environment. Check that the sheet in `DashboardView` passes `.environment(credentialsStore)`, and add it if it doesn't.
- [ ] **Step 2:** Update both `DashboardView` reset dialogs per the copy above. Replace every remaining `clear()` call site: `grep -rn "\.clear()" ios/SenseCAP_Weather macos/SenseCAP_Weather` lists none for `CredentialsStore` afterwards.
- [ ] **Step 3:** Add the strings and their seven translations to both catalogs.
- [ ] **Step 4: Run the full iOS and Mac test suites** (the Task 3, step 4 commands). Expected: all pass.
- [ ] **Step 5: Manual check (simulator):**
  - The Settings switch off → the offer no longer appears after "Reset This Device".
  - Switch on → it does.
  - "Reset and Remove Shared Copy" → a fresh start shows the setup guide, not the offer.
- [ ] **Step 6: Checkpoint.**

### Task 6: Documentation

**Files:**
- Modify: `ios/README.md`, `macos/README.md`, `docs/DESIGN.md`, `PRIVACY.md` (if it describes where credentials are stored), `CLAUDE.md` (only if a statement there becomes false)

- [ ] **Step 1:** In `ios/README.md` and `macos/README.md`, add a "Sharing credentials between devices" section covering:
  - the shared item, its access group and the JSON blob;
  - the default-on switch;
  - the offer at launch;
  - the two reset choices;
  - that the watch, Windows, Android and the Indicator aren't included.
- [ ] **Step 2:** In `macos/README.md`, correct the "Widgets" paragraph's claim that keychain sharing fails under automatic signing, to match Task 1's result. Also record the Developer ID result from Task 1, step 7.
- [ ] **Step 3:** In `docs/DESIGN.md`, add one paragraph where credentials storage is described. In `PRIVACY.md`, add a line that credentials can optionally sync through the user's own iCloud Keychain, end-to-end encrypted, and never to the developer.
- [ ] **Step 4: Final verification.**
  - Run the full iOS and Mac test suites.
  - Compile-check the watch target (`xcodebuild -project ios/SenseCAP_Weather.xcodeproj -target "SenseCAP_Weather Watch App" -destination 'generic/platform=watchOS' CODE_SIGNING_ALLOWED=NO build`). It must be unaffected.
  - Delete the scratch DerivedData folders.
- [ ] **Step 5: Checkpoint.** Summarise the changes for the user and ask whether to commit.
