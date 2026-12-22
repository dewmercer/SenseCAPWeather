// macos/SenseCAP_WeatherTests/Models/KeychainStoreTests.swift
//
// Purpose:
//   Unit tests for KeychainStore's local and shared-group items.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import XCTest
@testable import SenseCAP_Weather

/// Tests for KeychainStore (Models/KeychainStore.swift), exercised against
/// the real Keychain under a dedicated test key that's cleaned up after
/// each test: set/get/delete round trips, overwrite behavior, and
/// deleting a key that was never set.
final class KeychainStoreTests: XCTestCase {
    /// The dedicated Keychain account name used by every test in this class.
    private let key = "org.davemercer.sensecapweather.tests.keychain-key"

    /// The dedicated account name used by the shared (iCloud Keychain) tests.
    private let sharedKey = "org.davemercer.sensecapweather.tests.shared-key"

    /// Deletes the test keys so no test leaves state behind for the next run.
    override func tearDown() {
        KeychainStore.delete(forKey: key)
        KeychainStore.deleteShared(forKey: sharedKey)
        KeychainStore.delete(forKey: sharedKey)
        super.tearDown()
    }

    /// Reading a key with nothing stored under it must return nil.
    func testGetReturnsNilWhenNothingStored() {
        KeychainStore.delete(forKey: key)
        XCTAssertNil(KeychainStore.get(forKey: key))
    }

    /// A value written with set() must read back unchanged via get().
    func testSetThenGetRoundTrips() {
        KeychainStore.set("secret-value", forKey: key)
        XCTAssertEqual(KeychainStore.get(forKey: key), "secret-value")
    }

    /// A second set() call for the same key must overwrite the first value.
    func testSetOverwritesExistingValue() {
        KeychainStore.set("first", forKey: key)
        KeychainStore.set("second", forKey: key)
        XCTAssertEqual(KeychainStore.get(forKey: key), "second")
    }

    /// delete() must remove a previously-set value, so a later get() returns nil.
    func testDeleteRemovesValue() {
        KeychainStore.set("value", forKey: key)
        KeychainStore.delete(forKey: key)
        XCTAssertNil(KeychainStore.get(forKey: key))
    }

    /// Deleting a key that was never set must not throw or crash.
    func testDeletingNonexistentKeyDoesNotThrowOrCrash() {
        KeychainStore.delete(forKey: "org.davemercer.sensecapweather.tests.never-set")
    }

    // MARK: - Shared (synchronizable) items

    /// Data written with setShared() must read back unchanged via getShared().
    func testSharedSetThenGetRoundTrips() {
        XCTAssertTrue(KeychainStore.setShared(Data("blob".utf8), forKey: sharedKey))
        XCTAssertEqual(KeychainStore.getShared(forKey: sharedKey), Data("blob".utf8))
    }

    /// A second setShared() for the same key must overwrite the first value.
    func testSharedSetOverwrites() {
        XCTAssertTrue(KeychainStore.setShared(Data("a".utf8), forKey: sharedKey))
        XCTAssertTrue(KeychainStore.setShared(Data("b".utf8), forKey: sharedKey))
        XCTAssertEqual(KeychainStore.getShared(forKey: sharedKey), Data("b".utf8))
    }

    /// deleteShared() must remove the shared item, so getShared() returns nil.
    func testSharedDeleteRemoves() {
        XCTAssertTrue(KeychainStore.setShared(Data("blob".utf8), forKey: sharedKey))
        KeychainStore.deleteShared(forKey: sharedKey)
        XCTAssertNil(KeychainStore.getShared(forKey: sharedKey))
    }

    /// A local item and a shared item under the same account name must not
    /// see or overwrite each other.
    func testSharedAndLocalItemsAreSeparate() {
        KeychainStore.set("local", forKey: sharedKey)
        XCTAssertTrue(KeychainStore.setShared(Data("shared".utf8), forKey: sharedKey))
        XCTAssertEqual(KeychainStore.get(forKey: sharedKey), "local")
        XCTAssertEqual(KeychainStore.getShared(forKey: sharedKey), Data("shared".utf8))
    }
}
