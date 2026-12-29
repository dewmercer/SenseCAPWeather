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

    /// Save, load, keep the previous position, and clear.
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
        WidgetConfigStore.clear()
        XCTAssertNil(WidgetConfigStore.load())
    }

    /// Changing only a unit counts as a change (so the widgets reload), and
    /// keeps the saved position when none is passed.
    ///
    /// - Throws: If the test defaults suite or the saved configuration is unavailable.
    func testUnitChangeIsSaved() throws {
        let defaults = try XCTUnwrap(UserDefaults(suiteName: "WidgetConfigTests"))
        defaults.removePersistentDomain(forName: "WidgetConfigTests")
        defaults.set(TemperatureUnit.celsius.rawValue, forKey: UnitPreferenceKeys.temperature)
        let credentials = Credentials(deviceEUI: "EUI", apiID: "id", apiKey: "key")
        WidgetConfigStore.save(credentials: credentials,
                               position: DevicePosition(latitude: 1, longitude: 2), defaults: defaults)
        defaults.set(TemperatureUnit.fahrenheit.rawValue, forKey: UnitPreferenceKeys.temperature)
        XCTAssertTrue(WidgetConfigStore.save(credentials: credentials, position: nil, defaults: defaults))
        let loaded = try XCTUnwrap(WidgetConfigStore.load())
        XCTAssertEqual(loaded.unitPreferences.temperature, .fahrenheit)
        XCTAssertEqual(loaded.latitude, 1)
        XCTAssertEqual(loaded.longitude, 2)
    }
}
