// ios/SenseCAP_WeatherTests/Models/WidgetConfigTests.swift
//
// Purpose:
//   Unit tests for the configuration handed from the app to its widgets.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import XCTest
@testable import SenseCAP_Weather

/// Tests for `WidgetConfigStore` against the real keychain: what the app
/// saves, the widget extension can load, and Reset removes it.
final class WidgetConfigTests: XCTestCase {
    /// Removes the saved widget configuration after each test.
    override func tearDown() {
        WidgetConfigStore.clear()
        super.tearDown()
    }

    /// Save, load, keep the previous position, and clear.
    ///
    /// - Throws: If the test defaults suite or the saved configuration is unavailable.
    func testRoundTrip() throws {
        let defaults = try XCTUnwrap(UserDefaults(suiteName: "WidgetConfigTests"))
        defaults.removePersistentDomain(forName: "WidgetConfigTests")
        defaults.set("celsius", forKey: UnitPreferenceKeys.temperature)
        let credentials = Credentials(deviceEUI: "EUI", apiID: "id", apiKey: "key")
        XCTAssertTrue(WidgetConfigStore.save(credentials: credentials,
                                             position: DevicePosition(latitude: 1, longitude: 2), defaults: defaults))
        XCTAssertFalse(WidgetConfigStore.save(credentials: credentials, position: nil, defaults: defaults))
        let loaded = try XCTUnwrap(WidgetConfigStore.load())
        XCTAssertEqual(loaded.credentials, credentials)
        XCTAssertEqual(loaded.unitPreferences.temperature, .celsius)
        XCTAssertEqual(loaded.latitude, 1)
        WidgetConfigStore.clear()
        XCTAssertNil(WidgetConfigStore.load())
    }

    /// Changing any one of the four units counts as a change (so the widgets
    /// reload), and keeps the saved position when none is passed.
    ///
    /// - Throws: If the test defaults suite or the saved configuration is unavailable.
    func testEachUnitChangeIsSaved() throws {
        let defaults = try XCTUnwrap(UserDefaults(suiteName: "WidgetConfigTests"))
        defaults.removePersistentDomain(forName: "WidgetConfigTests")
        let credentials = Credentials(deviceEUI: "EUI", apiID: "id", apiKey: "key")
        WidgetConfigStore.save(credentials: credentials,
                               position: DevicePosition(latitude: 1, longitude: 2), defaults: defaults)

        var expected = UnitPreferences.default
        expected.temperature = try XCTUnwrap(TemperatureUnit.allCases.first { $0 != expected.temperature })
        expected.pressure = try XCTUnwrap(PressureUnit.allCases.first { $0 != expected.pressure })
        expected.speed = try XCTUnwrap(SpeedUnit.allCases.first { $0 != expected.speed })
        expected.rain = try XCTUnwrap(RainUnit.allCases.first { $0 != expected.rain })
        let changes = [
            (UnitPreferenceKeys.temperature, expected.temperature.rawValue),
            (UnitPreferenceKeys.pressure, expected.pressure.rawValue),
            (UnitPreferenceKeys.speed, expected.speed.rawValue),
            (UnitPreferenceKeys.rain, expected.rain.rawValue),
        ]
        for (key, value) in changes {
            defaults.set(value, forKey: key)
            XCTAssertTrue(WidgetConfigStore.save(credentials: credentials, position: nil, defaults: defaults), key)
        }

        let loaded = try XCTUnwrap(WidgetConfigStore.load())
        XCTAssertEqual(loaded.unitPreferences, expected)
        XCTAssertEqual(loaded.latitude, 1)
        XCTAssertEqual(loaded.longitude, 2)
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
