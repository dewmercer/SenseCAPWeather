// macos/SenseCAP_WeatherTests/Models/CredentialsStoreSharingTests.swift
//
// Purpose:
//   Tests for CredentialsStore's sharing logic (Models/Credentials.swift):
//   the share-across-devices preference, the shared copy written at sign-in,
//   the offer of shared credentials on a device with none, and the two kinds
//   of reset. The shared copy is an in-memory fake; local storage is real.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import XCTest
@testable import SenseCAP_Weather

/// CredentialsStore with a FakeSharedCredentialsStore and its own
/// UserDefaults suite.
final class CredentialsStoreSharingTests: XCTestCase {
    /// The UserDefaults suite these tests use, cleared around each test.
    private static let suiteName = "CredentialsStoreSharingTests"
    /// The test suite's defaults.
    private var defaults: UserDefaults!
    /// The fake shared store for the test.
    private var fake: FakeSharedCredentialsStore!
    /// One set of stand-in credentials.
    private let credentials = Credentials(deviceEUI: "2CF7F1C0XXXXXXXX", apiID: "id", apiKey: "key")
    /// Another, different set.
    private let other = Credentials(deviceEUI: "2CF7F1C0YYYYYYYY", apiID: "id2", apiKey: "key2")

    /// Starts each test with empty defaults, an empty fake and no local credentials.
    override func setUp() {
        super.setUp()
        defaults = UserDefaults(suiteName: Self.suiteName)
        defaults.removePersistentDomain(forName: Self.suiteName)
        fake = FakeSharedCredentialsStore()
        makeStore().clear(removingShared: false)
    }

    /// Removes the local credentials and the defaults suite.
    override func tearDown() {
        makeStore().clear(removingShared: false)
        defaults.removePersistentDomain(forName: Self.suiteName)
        super.tearDown()
    }

    /// A store using the test's fake and defaults.
    ///
    /// - Returns: A new CredentialsStore.
    private func makeStore() -> CredentialsStore {
        CredentialsStore(shared: fake, defaults: defaults)
    }

    /// Sharing is on until the user turns it off.
    func testSharingDefaultsToOn() {
        XCTAssertTrue(makeStore().sharesAcrossDevices)
    }

    /// Signing in with sharing on writes the shared copy.
    func testSaveWithSharingWritesSharedCopy() {
        makeStore().save(credentials, share: true)
        XCTAssertEqual(fake.stored, credentials)
    }

    /// Signing in with sharing off leaves an older shared copy alone and
    /// remembers the choice.
    func testSaveWithoutSharingLeavesSharedCopyAlone() {
        fake.stored = other
        let store = makeStore()
        store.save(credentials, share: false)
        XCTAssertEqual(fake.stored, other)
        XCTAssertEqual(fake.saveCount, 0)
        XCTAssertFalse(store.sharesAcrossDevices)
    }

    /// A failed shared write mustn't stop the local sign-in.
    func testSaveStillSavesLocallyWhenSharedWriteFails() {
        fake.failSaves = true
        let store = makeStore()
        store.save(credentials, share: true)
        XCTAssertEqual(store.credentials, credentials)
        XCTAssertEqual(makeStore().credentials, credentials)
    }

    /// With no local credentials, the shared ones are offered.
    func testOfferShownWhenOnlySharedExists() {
        fake.stored = credentials
        XCTAssertEqual(makeStore().sharedOffer, credentials)
    }

    /// With local credentials, nothing is offered.
    func testNoOfferWhenLocalCredentialsExist() {
        let store = makeStore()
        store.save(credentials, share: false)
        fake.stored = other
        XCTAssertNil(store.sharedOffer)
    }

    /// Turning sharing off removes the shared copy.
    func testTurningSharingOffDeletesSharedCopy() {
        let store = makeStore()
        store.save(credentials, share: true)
        store.setSharing(false)
        XCTAssertNil(fake.stored)
        XCTAssertFalse(store.sharesAcrossDevices)
    }

    /// Turning sharing on shares the current credentials.
    func testTurningSharingOnSharesCurrentCredentials() {
        let store = makeStore()
        store.save(credentials, share: false)
        store.setSharing(true)
        XCTAssertEqual(fake.stored, credentials)
        XCTAssertTrue(store.sharesAcrossDevices)
    }

    /// Resetting this device only keeps the shared copy, which is then offered.
    func testClearKeepingSharedCopy() {
        let store = makeStore()
        store.save(credentials, share: true)
        store.clear(removingShared: false)
        XCTAssertNil(store.credentials)
        XCTAssertEqual(fake.stored, credentials)
        XCTAssertEqual(store.sharedOffer, credentials)
        XCTAssertTrue(store.hasSharedCopy)
    }

    /// Resetting and removing the shared copy deletes it.
    func testClearRemovingSharedCopy() {
        let store = makeStore()
        store.save(credentials, share: true)
        store.clear(removingShared: true)
        XCTAssertNil(fake.stored)
        XCTAssertFalse(store.hasSharedCopy)
    }

    /// A device that signed in before sharing existed has local credentials
    /// but no stored preference: sharing starts off, since it was never offered.
    func testExistingSignInWithoutPreferenceStartsWithSharingOff() {
        makeStore().save(credentials, share: false)
        defaults.removeObject(forKey: "shareCredentialsAcrossDevices")
        let store = makeStore()
        XCTAssertFalse(store.sharesAcrossDevices)
        XCTAssertFalse(store.isSharing)
    }

    /// Sharing is only shown as active while a shared copy actually exists,
    /// e.g. not after another device removed it.
    func testIsSharingNeedsASharedCopy() {
        let store = makeStore()
        store.save(credentials, share: true)
        XCTAssertTrue(store.isSharing)
        fake.stored = nil
        XCTAssertFalse(store.isSharing)
        XCTAssertTrue(store.sharesAcrossDevices)
    }
}
