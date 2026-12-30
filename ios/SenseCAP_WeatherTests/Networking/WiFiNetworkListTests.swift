// ios/SenseCAP_WeatherTests/Networking/WiFiNetworkListTests.swift
//
// Purpose:
//   Tests for the list of Wi-Fi networks offered while pairing a display.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import XCTest
@testable import SenseCAP_Weather

/// Tests `WiFiNetworkList` and `WiFiNetworkChoice`.
final class WiFiNetworkListTests: XCTestCase {
    /// Strongest first, one entry per name (at its strongest), and no hidden networks.
    func testNames() {
        let found = [
            FoundAccessPoint(name: "Cafe", signal: -80), FoundAccessPoint(name: "Home", signal: -70),
            FoundAccessPoint(name: "", signal: -20), FoundAccessPoint(name: "\0\0", signal: -20),
            FoundAccessPoint(name: "Home", signal: -40), FoundAccessPoint(name: "Attic", signal: -80),
        ]
        XCTAssertEqual(WiFiNetworkList.names(from: found), ["Home", "Attic", "Cafe"])
        XCTAssertEqual(WiFiNetworkList.names(from: []), [])
    }

    /// Another search keeps the choice if it can.
    func testChoiceAfterSearch() {
        XCTAssertEqual(WiFiNetworkChoice.undecided.afterSearch(finding: ["Home"]), .undecided)
        XCTAssertEqual(WiFiNetworkChoice.listed("Home").afterSearch(finding: ["Cafe", "Home"]), .listed("Home"))
        XCTAssertEqual(WiFiNetworkChoice.listed("Home").afterSearch(finding: ["Cafe"]), .undecided)
        XCTAssertEqual(WiFiNetworkChoice.other.afterSearch(finding: ["Home"]), .other)
        XCTAssertEqual(WiFiNetworkChoice.undecided.afterSearch(finding: []), .other)
    }

    /// Only a typed name comes from the text field.
    func testSSID() {
        XCTAssertEqual(WiFiNetworkChoice.undecided.ssid(typed: "Typed"), "")
        XCTAssertEqual(WiFiNetworkChoice.listed("Home").ssid(typed: "Typed"), "Home")
        XCTAssertEqual(WiFiNetworkChoice.other.ssid(typed: "Typed"), "Typed")
    }
}
