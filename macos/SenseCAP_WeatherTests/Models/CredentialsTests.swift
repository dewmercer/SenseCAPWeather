// macos/SenseCAP_WeatherTests/Models/CredentialsTests.swift
//
// Purpose:
//   Unit tests for CredentialsStore's saving, reloading and clearing.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import XCTest
@testable import SenseCAP_Weather

/// Tests for CredentialsStore (Models/Credentials.swift), exercised against
/// the real Keychain/UserDefaults (cleared before and after each test):
/// the fresh-store default state, save-then-reload persistence across
/// instances, and clear(removingShared:)'s removal behavior. The shared
/// (iCloud Keychain) copy is a FakeSharedCredentialsStore, so these tests
/// never share anything.
final class CredentialsStoreTests: XCTestCase {
    /// The in-memory stand-in for the shared copy, used by every store in a test.
    private let fake = FakeSharedCredentialsStore()

    /// A store using the real local storage and the fake shared copy.
    ///
    /// - Returns: A new CredentialsStore.
    private func makeStore() -> CredentialsStore {
        CredentialsStore(shared: fake)
    }

    /// Clears any credentials left over from a previous test run before each test starts.
    override func setUp() {
        super.setUp()
        makeStore().clear(removingShared: false) // ensure a clean slate regardless of prior test runs
    }

    /// Clears credentials after each test so no test leaves state behind for the next.
    override func tearDown() {
        makeStore().clear(removingShared: false)
        super.tearDown()
    }

    /// A freshly-constructed store with nothing saved must report hasCredentials == false and credentials == nil.
    func testFreshStoreHasNoCredentials() {
        let store = makeStore()
        XCTAssertFalse(store.hasCredentials)
        XCTAssertNil(store.credentials)
    }

    /// Credentials saved by one store instance must be visible (identical) from a freshly-constructed second instance.
    func testSaveThenReloadPersistsCredentials() {
        let store = makeStore()
        let credentials = Credentials(deviceEUI: "EUI123", apiID: "id", apiKey: "key")
        store.save(credentials)

        let reloaded = makeStore()
        XCTAssertEqual(reloaded.credentials, credentials)
        XCTAssertTrue(reloaded.hasCredentials)
    }

    /// clear(removingShared:) must remove credentials both from the in-memory instance and from persisted storage seen by a new instance.
    func testClearRemovesCredentials() {
        let store = makeStore()
        store.save(Credentials(deviceEUI: "EUI123", apiID: "id", apiKey: "key"))
        store.clear(removingShared: false)

        XCTAssertNil(store.credentials)
        let reloaded = makeStore()
        XCTAssertFalse(reloaded.hasCredentials)
    }
}
