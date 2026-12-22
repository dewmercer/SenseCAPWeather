// ios/SenseCAP_Weather/Models/SharedCredentialsStore.swift
// (Identical copy: macos/SenseCAP_Weather/Models/SharedCredentialsStore.swift.)
//
// Purpose:
//   The copy of the SenseCAP credentials shared with the user's other Apple
//   devices through iCloud Keychain: how it's encoded, and the store that
//   reads and writes it.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import Foundation

/// Reads and writes the shared copy of the credentials. `CredentialsStore`
/// talks to it through this protocol, so its logic can be tested with an
/// in-memory stand-in.
protocol SharedCredentialsStoring: AnyObject {
    /// The shared credentials, or nil if there are none (or they can't be read).
    ///
    /// - Returns: The stored credentials, or nil.
    func load() -> Credentials?

    /// Stores `credentials` as the shared copy, replacing any earlier one.
    ///
    /// - Parameter credentials: The credentials to share.
    /// - Returns: True if they were stored; false if the store refused them.
    @discardableResult
    func save(_ credentials: Credentials) -> Bool

    /// Removes the shared copy, if any.
    func delete()
}

/// How the shared copy is encoded: one JSON object holding all three values
/// (keys `deviceEUI`, `apiID`, `apiKey`), so a device never sees a
/// half-synced set.
enum SharedCredentialsCoding {
    /// Encodes `credentials` as the shared blob.
    ///
    /// - Parameter credentials: The credentials to encode.
    /// - Returns: Their JSON encoding.
    static func encode(_ credentials: Credentials) -> Data {
        // Encoding three strings can't fail.
        (try? JSONEncoder().encode(credentials)) ?? Data()
    }

    /// Decodes a shared blob.
    ///
    /// - Parameter data: The blob, as read from the keychain.
    /// - Returns: The credentials, or nil if `data` isn't a complete blob or
    ///   any value is blank (empty or only whitespace).
    static func decode(_ data: Data) -> Credentials? {
        guard let credentials = try? JSONDecoder().decode(Credentials.self, from: data) else { return nil }
        let values = [credentials.deviceEUI, credentials.apiID, credentials.apiKey]
        guard values.allSatisfy({ !$0.trimmingCharacters(in: .whitespaces).isEmpty }) else { return nil }
        return credentials
    }
}

/// The real shared store: one synchronizable keychain item (see
/// `KeychainStore.setShared(_:forKey:)`), which iCloud Keychain syncs to the
/// user's other Apple devices signed in to the same Apple Account.
final class KeychainSharedCredentialsStore: SharedCredentialsStoring {
    /// The keychain account name the shared item is stored under.
    private let account: String

    /// Creates a store for the shared item under `account`.
    ///
    /// - Parameter account: The keychain account name; the default is the
    ///   app's own, and tests pass a dedicated one.
    init(account: String = "sharedCredentials") {
        self.account = account
    }

    /// The shared credentials, or nil if there's no shared item or it can't
    /// be decoded.
    ///
    /// - Returns: The stored credentials, or nil.
    func load() -> Credentials? {
        KeychainStore.getShared(forKey: account).flatMap(SharedCredentialsCoding.decode)
    }

    /// Stores `credentials` as the shared item.
    ///
    /// - Parameter credentials: The credentials to share.
    /// - Returns: True if the keychain stored them.
    @discardableResult
    func save(_ credentials: Credentials) -> Bool {
        KeychainStore.setShared(SharedCredentialsCoding.encode(credentials), forKey: account)
    }

    /// Removes the shared item, here and (through iCloud Keychain) on the
    /// user's other devices.
    func delete() {
        KeychainStore.deleteShared(forKey: account)
    }
}
