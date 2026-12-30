// ios/SenseCAP_Weather Watch App/Models/KeychainStore.swift
//
// Purpose:
//   KeychainStore, a minimal wrapper over Keychain Services for string secrets.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import Foundation
import Security

/// Minimal wrapper around the Keychain Services API (no third-party
/// dependency — matches the rest of this project's stdlib-only approach).
/// Stores simple UTF-8 string secrets under a fixed service name.
enum KeychainStore {
    /// The `kSecAttrService` value every query in this type uses, so all
    /// secrets this app stores are grouped under one Keychain service
    /// namespace, distinct from any other app's items.
    private static let service = "org.davemercer.sensecapweather.credentials"

    /// Stores (or overwrites) a string secret under `key`.
    ///
    /// - Parameters:
    ///   - value: The UTF-8 string to store.
    ///   - key: The account name to store it under (see `baseQuery(forKey:)`).
    ///   - whileLocked: True to make it readable while the device is locked
    ///     (once it has been unlocked after starting up), for widgets that
    ///     refresh then, even if it's already stored otherwise. False leaves
    ///     that as it is; a new item is readable only while unlocked.
    /// - Returns: Nothing; Keychain failures are ignored.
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
    /// - Returns: Nothing; Keychain failures are ignored.
    static func delete(forKey key: String) {
        let query = baseQuery(forKey: key)
        SecItemDelete(query as CFDictionary)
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
