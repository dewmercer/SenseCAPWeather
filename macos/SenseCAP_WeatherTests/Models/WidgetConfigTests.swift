// macos/SenseCAP_WeatherTests/Models/WidgetConfigTests.swift
//
// Purpose:
//   Unit tests for the configuration handed from the app to its widgets.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import XCTest
@testable import SenseCAP_Weather

/// Tests for `WidgetConfigStore` in the real App Group container: what the app
/// saves, the widget extension can load, and Reset removes it.
final class WidgetConfigTests: XCTestCase {
    /// Removes the saved widget configuration after each test.
    override func tearDown() {
        WidgetConfigStore.clear()
        super.tearDown()
    }

    /// Save, load, change a unit, keep the previous position, and clear.
    ///
    /// - Throws: If the test defaults suite or the saved configuration is unavailable,
    ///   or the configuration file's attributes can't be read.
    func testRoundTrip() throws {
        let defaults = try XCTUnwrap(UserDefaults(suiteName: "WidgetConfigTests"))
        defaults.removePersistentDomain(forName: "WidgetConfigTests")
        defaults.set("celsius", forKey: UnitPreferenceKeys.temperature)
        let credentials = Credentials(deviceEUI: "EUI", apiID: "id", apiKey: "key")
        XCTAssertTrue(WidgetConfigStore.write("{}"))
        let attributes = try FileManager.default.attributesOfItem(atPath: try XCTUnwrap(WidgetConfigStore.fileURL).path)
        XCTAssertEqual((attributes[.posixPermissions] as? NSNumber)?.intValue, 0o600)
        WidgetConfigStore.clear()
        XCTAssertTrue(WidgetConfigStore.save(credentials: credentials,
                                             position: DevicePosition(latitude: 1, longitude: 2), defaults: defaults))
        XCTAssertFalse(WidgetConfigStore.save(credentials: credentials, position: nil, defaults: defaults))
        let loaded = try XCTUnwrap(WidgetConfigStore.load())
        XCTAssertEqual(loaded.credentials, credentials)
        XCTAssertEqual(loaded.unitPreferences.temperature, .celsius)
        XCTAssertEqual(loaded.latitude, 1)
        // Changing only a unit is saved, and keeps the position.
        defaults.set(TemperatureUnit.fahrenheit.rawValue, forKey: UnitPreferenceKeys.temperature)
        XCTAssertTrue(WidgetConfigStore.save(credentials: credentials, position: nil, defaults: defaults))
        let changed = try XCTUnwrap(WidgetConfigStore.load())
        XCTAssertEqual(changed.unitPreferences.temperature, .fahrenheit)
        XCTAssertEqual(changed.latitude, 1)
        WidgetConfigStore.clear()
        XCTAssertNil(WidgetConfigStore.load())
    }
}
