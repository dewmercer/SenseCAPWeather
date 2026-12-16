# Sharing sign-in credentials across Apple devices

Date: 2026-12-16. Status: approved, ready to plan.

## Intent

Someone who uses SenseCAP Weather on an iPhone, iPad and Mac should only
have to find and type their SenseCAP Device EUI, Application ID and API Key
once. When they sign in, they can choose to share the credentials with
their other Apple devices. When the app later starts with no credentials
of its own and finds shared ones, it offers to reuse them or to take new
ones.

## Goals

- A "Share with my other devices" switch on the sign-in form (iOS and Mac).
  It's on by default, with one line saying it uses iCloud Keychain and the
  API key stays end-to-end encrypted.
- After "Get Started" succeeds, the credentials are saved locally as they
  are today, and also as one shared item if the switch is on.
- On a launch with no local credentials, if a shared item exists, the app
  shows a "Use saved station?" screen in place of the setup guide. It shows
  the station's EUI, with "Use These" and "Enter Different Credentials".
  - "Use These" verifies the credentials with SenseCAP (the same live check
    as the form) before saving them locally.
  - If the check fails, the form opens with the error shown.
- In Settings, the same switch, to turn sharing on or off later.
  - Turning it on shares the current credentials.
  - Turning it off deletes the shared copy.
- "Reset" (Settings → Change Device) asks whether to remove the shared copy
  too, or keep it for the other devices.
- Every new user-visible string is translated into all seven languages
  (project rule).

## Non-goals

- Windows, Android and the Indicator: iCloud Keychain can't reach them, and
  the project has no server.
- The watch already gets its credentials from the iPhone over
  WatchConnectivity, and that doesn't change.
- Widgets keep their current handover: the iOS keychain group, and the
  Mac's App Group file.

## Anti-goals

- The API key must never leave Apple's end-to-end-encrypted iCloud
  Keychain. That rules out iCloud key-value storage, CloudKit, or any file.
- Credentials that stop working must not drop the user into a broken
  dashboard: they're always checked before being accepted.
- No extra prompts for someone who doesn't use iCloud Keychain. If it's off,
  nothing is found at launch and onboarding behaves as it does today.

## Approaches

1. **iCloud Keychain synchronizable item (chosen).** One generic-password
   item with `kSecAttrSynchronizable = true`, in an access group both apps
   share, holding EUI, App ID and key as a small JSON blob.
   - End-to-end encrypted, and no iCloud capability or server is needed.
   - Needs the Mac app to have a provisioning-profile-backed
     `keychain-access-groups` entitlement and to use the data-protection
     keychain.
2. **iCloud key-value store (`NSUbiquitousKeyValueStore`).** Simple, but the
   data isn't end-to-end encrypted, and it needs the iCloud capability on
   every App ID. Rejected by the anti-goal above.
3. **CloudKit private database.** Heavier, needs an iCloud container and a
   schema, and isn't end-to-end encrypted unless it uses encrypted fields.
   That's more machinery for one record, so rejected.

## Constraints and decisions

- **One item, one blob.** The shared item is a JSON blob with all three
  values, so a device never sees a half-synced set.
  - The account name is `sharedCredentials`, under the existing service
    name.
  - Its access group is the same team-prefixed group on both platforms:
    `439DFSB44F.org.davemercer.sensecapweather.shared`. That's the iOS
    group the widgets already use, so the Mac needs the same entitlement.
- **Local storage stays as is.** Each device keeps its own local copy
  exactly as today: EUI in UserDefaults, ID and key in the non-synced
  keychain. The shared item is only an offer to copy from. Turning sharing
  off on one device doesn't sign any device out.
- **Saving.** "Get Started", or turning the switch on, writes or replaces
  the shared item with the current credentials. A later sign-in with
  different credentials and sharing on replaces it too.
- **Where the switch state lives.** It's stored per device (UserDefaults).
- **Mac signing, spiked first.** The Mac app has to run with the
  keychain-access-groups entitlement and `kSecUseDataProtectionKeychain`
  under a provisioning profile, for development and for App Store/TestFlight
  builds. The GitHub Developer ID build may not be able to carry the
  entitlement. If it can't, that build compiles the feature out or hides it;
  the spike decides which.
- **iOS signing.** The wildcard ad-hoc profile already grants
  `439DFSB44F.*` keychain groups, so it needs no profile change.
- **Tests.** Sync itself can't be tested in CI, so unit tests cover:
  - encoding and decoding the blob;
  - the store logic (save, load, delete) against the real keychain, with
    synchronizable items where the simulator allows it;
  - the onboarding decision (local credentials, shared credentials, or
    nothing).

## Left to the builder

- Exact view layout and wording, within the strings above.
- Whether the "Use saved station?" screen is its own view or a mode of
  OnboardingView.
- How the Mac's README and `project.yml` comments describe the signing
  change. The current README says keychain sharing doesn't work under
  automatic signing; if the spike finds that's no longer true, update it.
