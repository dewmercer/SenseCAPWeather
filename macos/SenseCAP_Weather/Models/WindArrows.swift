// macos/SenseCAP_Weather/Models/WindArrows.swift
// Purpose:
//   The Wind Direction history chart's arrow strip and compass: the user's
//   choice of which way the arrows point, and the maths that turns a long
//   series of direction readings into a few arrows (circular averaging).
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import Foundation

/// Which way a wind arrow points: toward where the wind is coming FROM (the
/// meteorological convention — a north wind points up) or where it is going TO.
enum WindArrowConvention: String, CaseIterable, Identifiable {
    /// The arrow points at the wind's source. The default.
    case from
    /// The arrow points the way the wind is blowing.
    case to

    /// `Identifiable` conformance: the raw storage string.
    var id: String { rawValue }

    /// The settings key (UserDefaults / `@AppStorage`) this choice is stored under. Shared with the other platforms.
    static let storageKey = "windArrowConvention"

    /// The default raw value for `@AppStorage`.
    static let defaultStorageValue = WindArrowConvention.from.rawValue

    /// The string persisted for this choice.
    var storageValue: String { rawValue }

    /// Parses a persisted string.
    ///
    /// - Parameter raw: The stored string; may be empty or garbage.
    /// - Returns: The matching convention, or `.from` if `raw` isn't recognised.
    static func fromStorage(_ raw: String) -> WindArrowConvention {
        WindArrowConvention(rawValue: raw) ?? .from
    }

    /// The clockwise rotation, from straight up, for an arrow drawn pointing up at 0°.
    ///
    /// - Parameter windDirectionDegrees: The reported wind direction, the bearing the wind blows FROM; any finite value.
    /// - Returns: Degrees in [0, 360): the direction itself for `.from`, the opposite bearing for `.to`.
    func rotation(forWindDirection windDirectionDegrees: Double) -> Double {
        let bearing = self == .from ? windDirectionDegrees : windDirectionDegrees + 180
        return WindArrows.normalized(bearing)
    }
}

/// One arrow on the strip: a stretch of the history boiled down to a single direction.
struct WindArrow: Identifiable {
    /// Synthetic identity (the arrow's position in the strip).
    let id: Int
    /// The middle of the stretch of time this arrow summarises.
    let date: Date
    /// The circular mean of the stretch's directions, in [0, 360) — the bearing the wind blew FROM.
    let degrees: Double
    /// The mean wind speed over the stretch in m/s, or nil when no speed readings fell in it.
    let speedMPS: Double?
}

/// Pure helpers behind the Wind Direction chart (no UI, so they're unit-tested).
enum WindArrows {
    /// Wind Direction's SenseCAP measurement ID.
    static let directionID = "4104"

    /// Wind Speed's SenseCAP measurement ID (colours the arrows).
    static let speedID = "4105"

    /// Speed band edges in m/s used to colour arrows: below the first is calm, then light, moderate, strong. Ascending.
    static let speedBandEdgesMPS: [Double] = [1.5, 5.5, 10.8]

    /// The wind speed in m/s at which the compass needle reaches full size; faster winds stay full size. Must be > 0.
    static let needleFullSizeMPS = 8.0

    /// The needle's size, as a fraction of full size, when no wind speed is known. In (0, 1].
    static let needleUnknownSpeedScale = 0.8

    /// The needle's size, as a fraction of full size, when the wind is calm. In (0, 1).
    static let needleMinimumScale = 0.6

    /// How big the compass needle is drawn for a wind speed: growing linearly from `needleMinimumScale` (calm)
    /// to 1 at `needleFullSizeMPS`.
    ///
    /// - Parameter mps: Wind speed in m/s, or nil if unknown; negatives count as calm.
    /// - Returns: A scale in [`needleMinimumScale`, 1], or `needleUnknownSpeedScale` when `mps` is nil.
    static func needleScale(forMPS mps: Double?) -> Double {
        guard let mps else { return needleUnknownSpeedScale }
        let fraction = min(max(mps / needleFullSizeMPS, 0), 1)
        return needleMinimumScale + (1 - needleMinimumScale) * fraction
    }

    /// Wraps any bearing into [0, 360).
    ///
    /// - Parameter degrees: Any finite angle in degrees, negative included.
    /// - Returns: The equivalent bearing in [0, 360).
    static func normalized(_ degrees: Double) -> Double {
        let wrapped = degrees.truncatingRemainder(dividingBy: 360)
        return wrapped < 0 ? wrapped + 360 : wrapped
    }

    /// The average of several bearings, treating them as angles (so 350° and 10° average to 0°, not 180°).
    ///
    /// - Parameter degrees: Bearings in degrees; any finite values.
    /// - Returns: The mean bearing in [0, 360), or nil if `degrees` is empty or the bearings cancel out exactly (e.g. 0° and 180°).
    static func circularMean(_ degrees: [Double]) -> Double? {
        guard !degrees.isEmpty else { return nil }
        let x = degrees.reduce(0) { $0 + cos($1 * .pi / 180) }
        let y = degrees.reduce(0) { $0 + sin($1 * .pi / 180) }
        guard hypot(x, y) > 1e-9 else { return nil }
        return normalized(atan2(y, x) * 180 / .pi)
    }

    /// Which speed band a wind speed falls in.
    ///
    /// - Parameter mps: Wind speed in m/s; any value (negatives count as calm).
    /// - Returns: 0 (calm) up to `speedBandEdgesMPS.count` (strong).
    static func speedBand(forMPS mps: Double) -> Int {
        speedBandEdgesMPS.filter { mps >= $0 }.count
    }

    /// Boils a direction series (and, optionally, its wind-speed series) down to about `targetCount` arrows.
    ///
    /// The window is cut into equal time buckets; each non-empty bucket becomes one arrow at the bucket's
    /// middle, pointing along the circular mean of its directions, carrying the mean speed of the speed
    /// readings in the same bucket.
    ///
    /// - Parameters:
    ///   - directions: Direction readings (degrees); any order.
    ///   - speeds: Wind-speed readings in m/s; any order, may be empty.
    ///   - domain: The window to summarise; readings outside it are ignored.
    ///   - targetCount: How many buckets to cut the window into; values below 1 are treated as 1.
    /// - Returns: Arrows in time order; empty if no direction falls in the window.
    static func arrows(directions: [HistoryPoint], speeds: [HistoryPoint], in domain: ClosedRange<Date>, targetCount: Int) -> [WindArrow] {
        let buckets = max(targetCount, 1)
        let span = max(domain.upperBound.timeIntervalSince(domain.lowerBound), 1)
        let width = span / Double(buckets)

        /// Which bucket a date belongs to; the window's final instant belongs to the last bucket.
        ///
        /// - Parameter date: A date inside the window.
        /// - Returns: Its bucket index, 0 to `buckets - 1`.
        func index(of date: Date) -> Int {
            min(Int(date.timeIntervalSince(domain.lowerBound) / width), buckets - 1)
        }

        var directionBuckets = [[Double]](repeating: [], count: buckets)
        var speedBuckets = [[Double]](repeating: [], count: buckets)
        for point in directions where domain.contains(point.date) {
            directionBuckets[index(of: point.date)].append(point.value)
        }
        for point in speeds where domain.contains(point.date) {
            speedBuckets[index(of: point.date)].append(point.value)
        }

        return directionBuckets.enumerated().compactMap { offset, values in
            guard let mean = circularMean(values) ?? values.first.map(normalized) else { return nil }
            let speed = speedBuckets[offset].isEmpty ? nil : speedBuckets[offset].reduce(0, +) / Double(speedBuckets[offset].count)
            let middle = domain.lowerBound.addingTimeInterval((Double(offset) + 0.5) * width)
            return WindArrow(id: offset, date: middle, degrees: mean, speedMPS: speed)
        }
    }

    /// The reading closest in time to `date`.
    ///
    /// - Parameters:
    ///   - points: Readings to search; any order.
    ///   - date: The target time.
    /// - Returns: The nearest point, or nil if `points` is empty.
    static func nearest(in points: [HistoryPoint], to date: Date) -> HistoryPoint? {
        points.min { abs($0.date.timeIntervalSince(date)) < abs($1.date.timeIntervalSince(date)) }
    }
}
