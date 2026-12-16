// macos/SenseCAP_WeatherTests/Support/FakeSharedCredentialsStore.swift
//
// Purpose:
//   An in-memory SharedCredentialsStoring for tests, so CredentialsStore's
//   sharing logic can be tested without writing to iCloud Keychain.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

@testable import SenseCAP_Weather

/// Holds the "shared" credentials in memory and counts calls.
final class FakeSharedCredentialsStore: SharedCredentialsStoring {
    /// The shared credentials, or nil for none.
    var stored: Credentials?
    /// When true, save() refuses (returns false) and stores nothing, like a
    /// keychain write without the entitlement.
    var failSaves = false
    /// How many times save() has been called (0 or more).
    private(set) var saveCount = 0
    /// How many times delete() has been called (0 or more).
    private(set) var deleteCount = 0

    /// Returns `stored`.
    func load() -> Credentials? { stored }

    /// Stores `credentials` unless `failSaves` is set.
    ///
    /// - Parameter credentials: The credentials to "share".
    /// - Returns: False if `failSaves` is set, else true.
    @discardableResult
    func save(_ credentials: Credentials) -> Bool {
        saveCount += 1
        guard !failSaves else { return false }
        stored = credentials
        return true
    }

    /// Clears `stored`.
    func delete() {
        deleteCount += 1
        stored = nil
    }
}
