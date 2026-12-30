// macos/SenseCAP_Weather/Models/KeychainStore.swift
//
// Purpose:
//   KeychainStore, a small wrapper over the Keychain Services API for local and
//   iCloud-synced string and data secrets.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import Foundation
import OSLog
import Security

/// Minimal wrapper around the Keychain Services API (no third-party
/// dependency — matches the rest of this project's stdlib-only approach).
/// Stores simple UTF-8 string secrets under a fixed service name.
enum KeychainStore {
    /// The `kSecAttrService` value every query in this type uses, so all
    /// secrets this app stores are grouped under one Keychain service
    /// namespace, distinct from any other app's items.
    private static let service = "org.davemercer.sensecapweather.credentials"

    /// The keychain access group shared items live in: the team-prefixed
    /// group both the iOS app (and its widgets) and the Mac app list in
    /// their `keychain-access-groups` entitlement, so an item one writes
    /// the other can read once iCloud Keychain has synced it.
    static let sharedAccessGroup = "439DFSB44F.org.davemercer.sensecapweather.shared"

    /// Logs keychain failures for shared items (their status codes only,
    /// never the data).
    private static let logger = Logger(subsystem: "org.davemercer.sensecapweather", category: "keychain")

    /// Stores (or overwrites) a string secret under `key`.
    ///
    /// - Parameters:
    ///   - value: The UTF-8 string to store.
    ///   - key: The account name to store it under (see `baseQuery(forKey:)`).
    ///   - whileLocked: True to make it readable while the device is locked
    ///     (once it has been unlocked after starting up), for widgets that
    ///     refresh then, even if it's already stored otherwise. False leaves
    ///     that as it is; a new item is readable only while unlocked.
    static func set(_ value: String, forKey key: String, whileLocked: Bool = false) {
        var attributes: [String: Any] = [kSecValueData as String: Data(value.utf8)]
        if whileLocked {
            attributes[kSecAttrAccessible as String] = kSecAttrAccessibleAfterFirstUnlock
        }
        var query = baseQuery(forKey: key)

        if SecItemCopyMatching(query as CFDictionary, nil) == errSecSuccess {
            SecItemUpdate(query as CFDictionary, attributes as CFDictionary)
        } else {
            query.merge(attributes) { _, new in new }
            SecItemAdd(query as CFDictionary, nil)
        }
    }

    /// Retrieves a previously-stored string secret.
    ///
    /// - Parameter key: The account name it was stored under.
    /// - Returns: The stored string, or nil if nothing is stored under
    ///   `key` (or it can't be decoded as UTF-8).
    static func get(forKey key: String) -> String? {
        var query = baseQuery(forKey: key)
        query[kSecReturnData as String] = true
        query[kSecMatchLimit as String] = kSecMatchLimitOne

        var result: AnyObject?
        let status = SecItemCopyMatching(query as CFDictionary, &result)
        guard status == errSecSuccess, let data = result as? Data else { return nil }
        return String(data: data, encoding: .utf8)
    }

    /// Removes a stored secret, if any exists under `key`.
    ///
    /// - Parameter key: The account name to remove.
    static func delete(forKey key: String) {
        let query = baseQuery(forKey: key)
        SecItemDelete(query as CFDictionary)
    }

    /// Stores (or overwrites) `data` as a shared item under `key`: one that
    /// iCloud Keychain syncs to the user's other Apple devices (when it's
    /// turned on; otherwise it stays on this device). Shared items are
    /// separate from the local ones `set(_:forKey:)` stores, even under the
    /// same key.
    ///
    /// - Parameters:
    ///   - data: The bytes to store.
    ///   - key: The account name to store them under.
    /// - Returns: True if the item was stored; false (and logged) if the
    ///   keychain refused it, e.g. for a missing entitlement.
    @discardableResult
    static func setShared(_ data: Data, forKey key: String) -> Bool {
        var query = sharedQuery(forKey: key)
        let status: OSStatus
        if SecItemCopyMatching(query as CFDictionary, nil) == errSecSuccess {
            let attributes: [String: Any] = [kSecValueData as String: data]
            status = SecItemUpdate(query as CFDictionary, attributes as CFDictionary)
        } else {
            query[kSecValueData as String] = data
            status = SecItemAdd(query as CFDictionary, nil)
        }
        if status != errSecSuccess {
            logger.error("Couldn't store shared keychain item: OSStatus \(status)")
        }
        return status == errSecSuccess
    }

    /// Retrieves a shared item stored by `setShared(_:forKey:)`, on this
    /// device or (via iCloud Keychain) another.
    ///
    /// - Parameter key: The account name it was stored under.
    /// - Returns: The stored bytes, or nil if there's no shared item under `key`.
    static func getShared(forKey key: String) -> Data? {
        var query = sharedQuery(forKey: key)
        query[kSecReturnData as String] = true
        query[kSecMatchLimit as String] = kSecMatchLimitOne

        var result: AnyObject?
        let status = SecItemCopyMatching(query as CFDictionary, &result)
        guard status == errSecSuccess else { return nil }
        return result as? Data
    }

    /// Removes the shared item under `key`, if any, from this device and
    /// (via iCloud Keychain) the user's other devices.
    ///
    /// - Parameter key: The account name to remove.
    static func deleteShared(forKey key: String) {
        SecItemDelete(sharedQuery(forKey: key) as CFDictionary)
    }

    /// The base query for a shared item: `baseQuery(forKey:)` made
    /// synchronizable, in `sharedAccessGroup`, in the data-protection
    /// keychain (which macOS needs for synchronizable items; iOS has no
    /// other).
    ///
    /// - Parameter key: The account name to scope the query to.
    /// - Returns: A query dictionary for the SecItem functions.
    private static func sharedQuery(forKey key: String) -> [String: Any] {
        var query = baseQuery(forKey: key)
        query[kSecAttrSynchronizable as String] = true
        query[kSecAttrAccessGroup as String] = sharedAccessGroup
        query[kSecUseDataProtectionKeychain as String] = true
        return query
    }

    /// Builds the base Keychain query dictionary shared by every operation
    /// above: a generic password item scoped to `service` and `key`.
    ///
    /// - Parameter key: The account name (`kSecAttrAccount`) to scope the
    ///   query to.
    /// - Returns: A query dictionary suitable for `SecItemCopyMatching`/
    ///   `SecItemAdd`/`SecItemUpdate`/`SecItemDelete`, before each caller
    ///   adds its own operation-specific keys.
    private static func baseQuery(forKey key: String) -> [String: Any] {
        [
            kSecClass as String: kSecClassGenericPassword,
            kSecAttrService as String: service,
            kSecAttrAccount as String: key,
        ]
    }
}
