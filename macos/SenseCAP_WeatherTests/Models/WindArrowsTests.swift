// macos/SenseCAP_WeatherTests/Models/WindArrowsTests.swift
// Purpose:
//   Tests for WindArrows.swift: the arrow-direction setting, circular
//   averaging, speed bands, and bucketing a series into arrows.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import XCTest
@testable import SenseCAP_Weather

/// Tests for the Wind Direction chart's pure logic.
final class WindArrowsTests: XCTestCase {
    /// A fixed start so bucket maths is deterministic.
    private let start = Date(timeIntervalSince1970: 1_800_000_000)

    /// Builds a history point `minutes` after `start`.
    ///
    /// - Parameters:
    ///   - minutes: Minutes after `start`.
    ///   - value: The point's value.
    /// - Returns: The history point.
    private func point(_ minutes: Double, _ value: Double) -> HistoryPoint {
        HistoryPoint(date: start.addingTimeInterval(minutes * 60), value: value)
    }

    /// Unknown stored values read as "from" (the default).
    func testUnknownStoredValueIsFrom() {
        XCTAssertEqual(WindArrowConvention.fromStorage(""), .from)
        XCTAssertEqual(WindArrowConvention.fromStorage("sideways"), .from)
        XCTAssertEqual(WindArrowConvention.fromStorage("to"), .to)
        XCTAssertEqual(WindArrowConvention.storageKey, "windArrowConvention")
        XCTAssertEqual(WindArrowConvention.defaultStorageValue, "from")
    }

    /// "From" points at the reported bearing; "to" points the opposite way, wrapping past 360.
    func testRotation() {
        XCTAssertEqual(WindArrowConvention.from.rotation(forWindDirection: 90), 90, accuracy: 1e-9)
        XCTAssertEqual(WindArrowConvention.to.rotation(forWindDirection: 90), 270, accuracy: 1e-9)
        XCTAssertEqual(WindArrowConvention.to.rotation(forWindDirection: 270), 90, accuracy: 1e-9)
        XCTAssertEqual(WindArrowConvention.from.rotation(forWindDirection: 360), 0, accuracy: 1e-9)
        XCTAssertEqual(WindArrowConvention.from.rotation(forWindDirection: -10), 350, accuracy: 1e-9)
    }

    /// Bearings either side of north average to north, not south.
    ///
    /// - Throws: If a value expected to be non-nil is nil.
    func testCircularMeanAcrossNorth() throws {
        let mean = try XCTUnwrap(WindArrows.circularMean([350, 10]))
        XCTAssertEqual(min(mean, 360 - mean), 0, accuracy: 1e-6)
        XCTAssertEqual(try XCTUnwrap(WindArrows.circularMean([80, 100])), 90, accuracy: 1e-6)
    }

    /// No bearings, or exactly opposite ones, have no mean.
    func testCircularMeanUndefined() {
        XCTAssertNil(WindArrows.circularMean([]))
        XCTAssertNil(WindArrows.circularMean([0, 180]))
    }

    /// Speeds land in the band their edges define.
    func testSpeedBands() {
        XCTAssertEqual(WindArrows.speedBand(forMPS: 0), 0)
        XCTAssertEqual(WindArrows.speedBand(forMPS: 1.5), 1)
        XCTAssertEqual(WindArrows.speedBand(forMPS: 5.4), 1)
        XCTAssertEqual(WindArrows.speedBand(forMPS: 5.5), 2)
        XCTAssertEqual(WindArrows.speedBand(forMPS: 30), 3)
    }

    /// The needle grows with speed, is clamped at both ends, and has a mid-size fallback for unknown speed.
    func testNeedleScale() {
        XCTAssertEqual(WindArrows.needleScale(forMPS: 0), 0.6, accuracy: 1e-9)
        XCTAssertEqual(WindArrows.needleScale(forMPS: -4), 0.6, accuracy: 1e-9)
        XCTAssertEqual(WindArrows.needleScale(forMPS: 4), 0.8, accuracy: 1e-9)
        XCTAssertEqual(WindArrows.needleScale(forMPS: 8), 1, accuracy: 1e-9)
        XCTAssertEqual(WindArrows.needleScale(forMPS: 40), 1, accuracy: 1e-9)
        XCTAssertEqual(WindArrows.needleScale(forMPS: nil), 0.8, accuracy: 1e-9)
    }

    /// Readings collapse into one arrow per occupied bucket, with the bucket's mean speed.
    ///
    /// - Throws: If a value expected to be non-nil is nil.
    func testArrowsBucketing() throws {
        let domain = start...start.addingTimeInterval(60 * 60)
        let directions = [point(5, 350), point(10, 10), point(40, 180)]
        let speeds = [point(5, 2), point(10, 4), point(40, 8)]
        let arrows = WindArrows.arrows(directions: directions, speeds: speeds, in: domain, targetCount: 2)
        XCTAssertEqual(arrows.count, 2)
        XCTAssertEqual(min(arrows[0].degrees, 360 - arrows[0].degrees), 0, accuracy: 1e-6)
        XCTAssertEqual(try XCTUnwrap(arrows[0].speedMPS), 3, accuracy: 1e-9)
        XCTAssertEqual(arrows[1].degrees, 180, accuracy: 1e-6)
        XCTAssertEqual(arrows[0].date, start.addingTimeInterval(15 * 60))
    }

    /// Empty buckets make no arrow, readings outside the window are ignored, and missing speeds give nil.
    func testArrowsSkipEmptyAndOutOfWindow() {
        let domain = start...start.addingTimeInterval(60 * 60)
        let directions = [point(5, 90), point(-30, 270), point(120, 270)]
        let arrows = WindArrows.arrows(directions: directions, speeds: [], in: domain, targetCount: 4)
        XCTAssertEqual(arrows.count, 1)
        XCTAssertNil(arrows[0].speedMPS)
        XCTAssertTrue(WindArrows.arrows(directions: [], speeds: [], in: domain, targetCount: 4).isEmpty)
    }

    /// A reading exactly at the window's end belongs to the last bucket, not past it.
    func testArrowsIncludeWindowEnd() {
        let domain = start...start.addingTimeInterval(60 * 60)
        let arrows = WindArrows.arrows(directions: [point(60, 45)], speeds: [], in: domain, targetCount: 4)
        XCTAssertEqual(arrows.map(\.id), [3])
    }

    /// Nearest-in-time lookup picks the closer neighbour and tolerates an empty list.
    func testNearest() {
        let points = [point(0, 1), point(10, 2), point(20, 3)]
        XCTAssertEqual(WindArrows.nearest(in: points, to: start.addingTimeInterval(9 * 60))?.value, 2)
        XCTAssertNil(WindArrows.nearest(in: [], to: start))
    }
}
