// ios/SenseCAP_WeatherTests/Networking/DevicePreferencesMessageTests.swift
//
// Purpose:
//   Unit tests for the settings message and the device names used in pairing.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import XCTest
@testable import SenseCAP_Weather

/// Tests for `DevicePreferencesMessage` and `PairableDeviceName`.
final class DevicePreferencesMessageTests: XCTestCase {
    /// A settings store of its own, so the app's real settings are left alone.
    private var defaults: UserDefaults!
    /// The name of that store.
    private let suite = "DevicePreferencesMessageTests"

    /// Starts each test with no saved settings.
    override func setUp() {
        super.setUp()
        defaults = UserDefaults(suiteName: suite)
        defaults.removePersistentDomain(forName: suite)
    }

    /// Removes the test store.
    override func tearDown() {
        defaults.removePersistentDomain(forName: suite)
        super.tearDown()
    }

    /// Decodes a message. `data` is what `encode(_:)` returned; throws if it isn't a JSON object of strings.
    private func decode(_ data: Data?) throws -> [String: String] {
        try XCTUnwrap(JSONSerialization.jsonObject(with: XCTUnwrap(data)) as? [String: String])
    }

    /// With nothing saved, the app's defaults are sent.
    func testDefaults() throws {
        let message = try decode(DevicePreferencesMessage.encode(DevicePreferencesMessage.fields(from: defaults)))
        let units = UnitPreferences.default // depends on the region
        XCTAssertEqual(message, [
            "temperature": units.temperature.rawValue, "pressure": units.pressure.rawValue,
            "speed": units.speed.rawValue, "rain": units.rain.rawValue, "tileOrder": "",
            "hiddenTiles": "", "forecastModel": "automatic", "windArrowConvention": "from",
        ])
    }

    /// Saved settings are sent as stored.
    func testSavedSettings() throws {
        defaults.set("celsius", forKey: "unitTemperature")
        defaults.set("in", forKey: "unitRain")
        defaults.set("4105,air_quality", forKey: "tileOrder")
        defaults.set("4099", forKey: "hiddenTiles")
        defaults.set("gfs_seamless", forKey: "forecastModel")
        defaults.set("to", forKey: "windArrowConvention")
        let message = try decode(DevicePreferencesMessage.encode(DevicePreferencesMessage.fields(from: defaults)))
        XCTAssertEqual(message["temperature"], "celsius")
        XCTAssertEqual(message["rain"], "in")
        XCTAssertEqual(message["tileOrder"], "4105,air_quality")
        XCTAssertEqual(message["hiddenTiles"], "4099")
        XCTAssertEqual(message["forecastModel"], "gfs_seamless")
        XCTAssertEqual(message["windArrowConvention"], "to")
    }

    /// A long tile order loses its last IDs, and the hidden tiles are kept.
    func testLongTileOrderIsShortened() throws {
        let ids = (4000..<4200).map(String.init)
        defaults.set(TileOrder.encode(ids), forKey: "tileOrder")
        defaults.set("4099", forKey: "hiddenTiles")
        let data = DevicePreferencesMessage.encode(DevicePreferencesMessage.fields(from: defaults))
        let message = try decode(data)
        let sent = TileOrder.decode(message["tileOrder"] ?? "")
        XCTAssertLessThanOrEqual(data?.count ?? .max, DevicePreferencesMessage.maximumBytes)
        XCTAssertGreaterThan(sent.count, 30)
        XCTAssertEqual(sent, Array(ids.prefix(sent.count)))
        XCTAssertEqual(message["hiddenTiles"], "4099")
    }

    /// Something that can never fit gives nil rather than looping.
    func testImpossibleMessage() {
        XCTAssertNil(DevicePreferencesMessage.encode(["temperature": String(repeating: "x", count: 600)]))
    }

    /// Each kind of device is recognised by its name, which is shown in a friendlier form.
    func testDeviceNames() {
        XCTAssertTrue(PairableDeviceName.isReTerminal("PROV_E1002_A1B2C3"))
        XCTAssertEqual(PairableDeviceName.display("PROV_E1002_A1B2C3"), "reTerminal E1002 (A1B2C3)")
        // An Indicator whose address happens to start with E1002.
        XCTAssertFalse(PairableDeviceName.isReTerminal("PROV_E1002A"))
        XCTAssertEqual(PairableDeviceName.display("PROV_E1002A"), "SenseCAP Indicator (E1002A)")
        XCTAssertEqual(PairableDeviceName.display("PROV_FA0064"), "SenseCAP Indicator (FA0064)")
        // Someone else's device that uses the same pairing protocol.
        XCTAssertEqual(PairableDeviceName.display("PROV_Kitchen"), "PROV_Kitchen")
        XCTAssertEqual(PairableDeviceName.display("PROV_FA00641"), "PROV_FA00641")
    }
}
