// macos/SenseCAP_WeatherTests/Models/ForecastModelTests.swift
// Purpose:
//   Tests for ForecastModel (Models/ForecastModel.swift): storage round trips,
//   the fall-back-to-Automatic rule for unknown values, and Open-Meteo ids.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import XCTest
@testable import SenseCAP_Weather

/// Tests for the persisted forecast-source setting.
final class ForecastModelTests: XCTestCase {
    /// A missing, empty, or removed-model stored value must read as Automatic rather than crash or pick a model.
    func testUnknownStoredValueIsAutomatic() {
        XCTAssertEqual(ForecastModel.fromStorage(""), .automatic)
        XCTAssertEqual(ForecastModel.fromStorage("not_a_model"), .automatic)
    }

    /// Every case must survive being written to and read back from storage.
    func testRoundTripEveryCase() {
        for model in ForecastModel.allCases {
            XCTAssertEqual(ForecastModel.fromStorage(model.storageValue), model)
        }
    }

    /// Automatic has no Open-Meteo id (it means NWS first); every other case has one.
    func testAutomaticHasNoOpenMeteoID() {
        XCTAssertNil(ForecastModel.automatic.openMeteoID)
        for model in ForecastModel.allCases where model != .automatic {
            XCTAssertNotNil(model.openMeteoID)
        }
    }

    /// The shared cross-platform storage key and the ECMWF id are fixed by the spec.
    func testSpecPinnedValues() {
        XCTAssertEqual(ForecastModel.storageKey, "forecastModel")
        XCTAssertEqual(ForecastModel.ecmwf.openMeteoID, "ecmwf_ifs025")
        XCTAssertEqual(ForecastModel.automatic.storageValue, "automatic")
    }
}
