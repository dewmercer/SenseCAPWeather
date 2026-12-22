// macos/SenseCAP_Weather/Models/Credentials.swift
//
// Purpose:
//   The SenseCAP credentials (device EUI, API ID and key) and CredentialsStore,
//   which saves, loads, shares and clears them.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import Foundation
import OSLog

/// The three values collected once during onboarding (mirrors apache/config.ini's
/// [sensecap] section: device_eui, api_id, api_key).
struct Credentials: Equatable, Codable {
    /// The SenseCAP device EUI identifying which station this app talks to.
    var deviceEUI: String
    /// SenseCAP application/API ID, used for HTTP Basic auth.
    var apiID: String
    /// SenseCAP API key, used for HTTP Basic auth.
    var apiKey: String
}

/// Persists credentials so onboarding only ever runs once. The device EUI
/// isn't a secret, so it lives in UserDefaults; the API ID/key go in the
/// Keychain, matching how a real credential belongs on an Apple platform.
@Observable
final class CredentialsStore {
    /// UserDefaults/Keychain key names, namespaced here so they can't be
    /// mistyped inline at each call site below.
    private enum Key {
        /// UserDefaults key the device EUI is stored under (not a secret).
        static let deviceEUI = "deviceEUI"
        /// Keychain key the SenseCAP API ID is stored under.
        static let apiID = "apiID"
        /// Keychain key the SenseCAP API key is stored under.
        static let apiKey = "apiKey"
        /// UserDefaults key for whether this device shares its credentials
        /// with the user's other devices (a Bool; absent means true).
        static let shareAcrossDevices = "shareCredentialsAcrossDevices"
    }

    /// The copy shared with the user's other Apple devices (iCloud Keychain).
    @ObservationIgnored private let shared: SharedCredentialsStoring
    /// Where the device EUI and the sharing preference are kept.
    @ObservationIgnored private let defaults: UserDefaults
    /// Logs shared-copy failures (never the credentials themselves).
    @ObservationIgnored private let logger = Logger(subsystem: "org.davemercer.sensecapweather", category: "credentials")

    /// The currently-saved credentials, or nil if onboarding hasn't
    /// completed yet (or `clear(removingShared:)` was called). Read-only from
    /// outside this class; only `save`/`clear` may change it.
    private(set) var credentials: Credentials?

    /// Whether this device shares its credentials with the user's other
    /// Apple devices. On unless the user turned it off, at sign-in or in
    /// Settings, or signed in before sharing existed (they were never
    /// asked, so it starts off); change it with `setSharing(_:)` or
    /// `save(_:share:)`.
    private(set) var sharesAcrossDevices: Bool

    /// Creates the store, loading any previously-saved credentials from
    /// UserDefaults/Keychain immediately.
    ///
    /// - Parameters:
    ///   - shared: The shared copy; the default is the iCloud Keychain item,
    ///     and tests pass an in-memory stand-in.
    ///   - defaults: Where the device EUI and sharing preference live; the
    ///     default is the app's own, and tests pass a suite of their own.
    init(shared: SharedCredentialsStoring = KeychainSharedCredentialsStore(), defaults: UserDefaults = .standard) {
        self.shared = shared
        self.defaults = defaults
        // ScreenshotMode's credentials (Debug builds only, and only when the
        // screenshot script sets them) are used in memory, never saved.
        // ScreenshotMode supplies its own credentials, so the saved ones are
        // left unread: on a Mac, a build signed differently from the one
        // that saved them would stop at a keychain password prompt.
        let saved = ScreenshotMode.credentials == nil ? Self.load(from: defaults) : nil
        // The preview-video tour starts signed out, to show the sign-in form.
        credentials = ScreenshotMode.isDemo ? nil : (ScreenshotMode.credentials ?? saved)
        if let stored = defaults.object(forKey: Key.shareAcrossDevices) as? Bool {
            sharesAcrossDevices = stored
        } else {
            // Signed in before sharing existed: never offered, so off until
            // the user turns it on in Settings. Otherwise on, the default.
            sharesAcrossDevices = saved == nil
            if saved != nil {
                defaults.set(false, forKey: Key.shareAcrossDevices)
            }
        }
    }

    /// Whether onboarding has already completed and credentials are on file.
    var hasCredentials: Bool { credentials != nil }

    /// The shared credentials to offer at sign-in: the shared copy, but only
    /// while this device has no credentials of its own. Read afresh from the
    /// shared store each time.
    ///
    /// Nil if there's no readable shared copy.
    var sharedOffer: Credentials? {
        // Never during the preview-video tour, which shows the sign-in form.
        guard !ScreenshotMode.isDemo else { return nil }
        return credentials == nil ? shared.load() : nil
    }

    /// Whether a shared copy exists (this device's or another's).
    var hasSharedCopy: Bool { shared.load() != nil }

    /// Whether sharing is actually in effect: this device shares, and a
    /// shared copy exists. What the Settings switch shows, so it reads off
    /// when the shared write failed or another device removed the copy.
    var isSharing: Bool { sharesAcrossDevices && hasSharedCopy }

    /// Persists `credentials` with the current sharing preference. See
    /// `save(_:share:)`.
    ///
    /// - Parameter credentials: The values to save.
    func save(_ credentials: Credentials) {
        save(credentials, share: sharesAcrossDevices)
    }

    /// Persists `credentials` (device EUI to UserDefaults, API ID/key to the
    /// Keychain), updates `credentials` to match, and records `share` as the
    /// sharing preference. When `share` is true it also replaces the shared
    /// copy; if that fails (iCloud Keychain refused it) the failure is only
    /// logged, since the local save is what signs the user in. When false,
    /// an existing shared copy is left alone.
    ///
    /// - Parameters:
    ///   - credentials: The values to save.
    ///   - share: Whether to share them with the user's other devices.
    func save(_ credentials: Credentials, share: Bool) {
        // ScreenshotMode's preview-video tour signs in with credentials held
        // in memory only: nothing is written, locally or shared.
        if ScreenshotMode.isDemo {
            self.credentials = credentials
            return
        }
        defaults.set(credentials.deviceEUI, forKey: Key.deviceEUI)
        KeychainStore.set(credentials.apiID, forKey: Key.apiID)
        KeychainStore.set(credentials.apiKey, forKey: Key.apiKey)
        self.credentials = credentials
        setPreference(share)
        if share && !shared.save(credentials) {
            logger.error("Couldn't share the credentials through iCloud Keychain")
        }
    }

    /// Turns sharing on or off for this device: on shares the current
    /// credentials (if any); off removes the shared copy, which other
    /// devices keep their own local copies of, so nobody is signed out.
    ///
    /// - Parameter on: Whether to share.
    func setSharing(_ on: Bool) {
        setPreference(on)
        if on {
            if let credentials, !shared.save(credentials) {
                logger.error("Couldn't share the credentials through iCloud Keychain")
            }
        } else {
            shared.delete()
        }
    }

    /// Stores the sharing preference.
    ///
    /// - Parameter on: Whether this device shares its credentials.
    private func setPreference(_ on: Bool) {
        sharesAcrossDevices = on
        defaults.set(on, forKey: Key.shareAcrossDevices)
    }

    /// Clears saved credentials so onboarding runs again (e.g. "Reset" in
    /// Settings), optionally removing the shared copy too.
    ///
    /// - Parameter removingShared: True to delete the shared copy from every
    ///   device; false to keep it, so this device (and others) can reuse it.
    func clear(removingShared: Bool) {
        if removingShared {
            shared.delete()
        }
        defaults.removeObject(forKey: Key.deviceEUI)
        KeychainStore.delete(forKey: Key.apiID)
        KeychainStore.delete(forKey: Key.apiKey)
        // The widgets' copy too, so they fall back to their setup placeholder.
        WidgetConfigStore.clear()
        credentials = nil
    }

    /// Loads a `Credentials` value from UserDefaults/Keychain, if a complete
    /// set is present.
    ///
    /// - Parameter defaults: Where the device EUI is stored.
    /// - Returns: The saved credentials, or nil if any of the three pieces
    ///   is missing or empty (treated as "never onboarded").
    private static func load(from defaults: UserDefaults) -> Credentials? {
        guard
            let deviceEUI = defaults.string(forKey: Key.deviceEUI), !deviceEUI.isEmpty,
            let apiID = KeychainStore.get(forKey: Key.apiID), !apiID.isEmpty,
            let apiKey = KeychainStore.get(forKey: Key.apiKey), !apiKey.isEmpty
        else {
            return nil
        }
        return Credentials(deviceEUI: deviceEUI, apiID: apiID, apiKey: apiKey)
    }
}
