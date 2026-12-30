// ios/SenseCAP_Weather Watch AppTests/Models/WidgetConfigTests.swift
//
// Purpose:
//   XCTest cases for when the watch complications can read their configuration.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import XCTest
@testable import SenseCAP_Weather

/// Tests for `WidgetConfigStore` against the real keychain.
final class WidgetConfigTests: XCTestCase {
    /// Removes the saved configuration after each test.
    override func tearDown() {
        WidgetConfigStore.clear()
        super.tearDown()
    }

    /// When the saved widget configuration can be read.
    ///
    /// - Returns: Its `kSecAttrAccessible` value, or nil if nothing is saved.
    private func accessibility() -> String? {
        let query: [String: Any] = [
            kSecClass as String: kSecClassGenericPassword,
            kSecAttrAccount as String: WidgetConfigStore.key,
            kSecReturnAttributes as String: true,
        ]
        var result: AnyObject?
        guard SecItemCopyMatching(query as CFDictionary, &result) == errSecSuccess else { return nil }
        return (result as? [String: Any])?[kSecAttrAccessible as String] as? String
    }

    /// Lock Screen widgets and complications refresh while the device is
    /// locked, so the configuration must be readable then.
    func testConfigIsReadableWhileLocked() {
        WidgetConfigStore.save(credentials: Credentials(deviceEUI: "EUI", apiID: "id", apiKey: "key"), position: nil)
        XCTAssertEqual(accessibility(), kSecAttrAccessibleAfterFirstUnlock as String)
    }

    /// A configuration saved by an earlier version, readable only while
    /// unlocked, must be updated even though nothing in it has changed.
    ///
    /// - Throws: If the saved configuration is unavailable.
    func testConfigFromAnEarlierVersionBecomesReadableWhileLocked() throws {
        let credentials = Credentials(deviceEUI: "EUI", apiID: "id", apiKey: "key")
        WidgetConfigStore.save(credentials: credentials, position: nil)
        let json = try XCTUnwrap(KeychainStore.get(forKey: WidgetConfigStore.key))
        KeychainStore.delete(forKey: WidgetConfigStore.key)
        KeychainStore.set(json, forKey: WidgetConfigStore.key)
        XCTAssertEqual(accessibility(), kSecAttrAccessibleWhenUnlocked as String)

        XCTAssertFalse(WidgetConfigStore.save(credentials: credentials, position: nil))
        XCTAssertEqual(accessibility(), kSecAttrAccessibleAfterFirstUnlock as String)
    }
}
