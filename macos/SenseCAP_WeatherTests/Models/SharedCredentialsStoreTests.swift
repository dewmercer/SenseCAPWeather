// macos/SenseCAP_WeatherTests/Models/SharedCredentialsStoreTests.swift
//
// Purpose:
//   Tests for SharedCredentialsCoding and KeychainSharedCredentialsStore
//   (Models/SharedCredentialsStore.swift): the JSON blob shared through
//   iCloud Keychain, and the live store, against the real keychain under a
//   dedicated test account.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import XCTest
@testable import SenseCAP_Weather

/// Encoding/decoding of the shared blob, and the live store's
/// save/load/delete round trip.
final class SharedCredentialsStoreTests: XCTestCase {
    /// The dedicated keychain account the live-store tests use.
    private let account = "org.davemercer.sensecapweather.tests.sharedCredentials"

    /// A complete set of stand-in credentials.
    private let credentials = Credentials(deviceEUI: "2CF7F1C0XXXXXXXX", apiID: "ID", apiKey: "KEY")

    /// Removes the test account's shared item before each test.
    override func setUp() {
        super.setUp()
        KeychainStore.deleteShared(forKey: account)
    }

    /// Removes the test account's shared item after each test.
    override func tearDown() {
        KeychainStore.deleteShared(forKey: account)
        super.tearDown()
    }

    /// Encoding then decoding must give back the same credentials.
    func testEncodeDecodeRoundTrips() {
        XCTAssertEqual(SharedCredentialsCoding.decode(SharedCredentialsCoding.encode(credentials)), credentials)
    }

    /// Data that isn't a complete blob (not JSON, a missing field, empty)
    /// must decode to nil.
    func testDecodeRejectsMalformedData() {
        XCTAssertNil(SharedCredentialsCoding.decode(Data("not json".utf8)))
        XCTAssertNil(SharedCredentialsCoding.decode(Data("{\"deviceEUI\":\"X\"}".utf8)))
        XCTAssertNil(SharedCredentialsCoding.decode(Data()))
    }

    /// A blob with a blank field must decode to nil.
    func testDecodeRejectsBlankFields() {
        let blob = Data("{\"deviceEUI\":\"2CF7F1C0XXXXXXXX\",\"apiID\":\"ID\",\"apiKey\":\"  \"}".utf8)
        XCTAssertNil(SharedCredentialsCoding.decode(blob))
    }

    /// The live store must save, load and delete through the keychain.
    func testLiveStoreSaveLoadDelete() {
        let store = KeychainSharedCredentialsStore(account: account)
        XCTAssertTrue(store.save(credentials))
        XCTAssertEqual(store.load(), credentials)
        store.delete()
        XCTAssertNil(store.load())
    }

    /// The live store must treat an unreadable shared item as no item.
    func testLiveStoreLoadIgnoresGarbage() {
        KeychainStore.setShared(Data("garbage".utf8), forKey: account)
        XCTAssertNil(KeychainSharedCredentialsStore(account: account).load())
    }
}
