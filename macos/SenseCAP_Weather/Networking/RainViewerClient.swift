// macos/SenseCAP_Weather/Networking/RainViewerClient.swift
//
// Purpose:
//   RainViewerClient, which fetches RainViewer's radar frame list and builds tile
//   URL templates.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import Foundation

/// RainViewer's public weather-radar API (https://www.rainviewer.com/api.html)
/// — the frame list behind the Radar card. Free, keyless, for personal use,
/// with the attribution "Weather data by RainViewer" shown on the map. Same
/// source and settings as apache/cgi-bin/_dashboard_cards.py's radar.
struct RainViewerClient {
    /// The frame index: tile host plus the past ~2 hours of radar frames.
    static let mapsURL = URL(string: "https://api.rainviewer.com/public/weather-maps.json")!

    /// Deepest zoom RainViewer's free tiles serve; the map is kept at or
    /// above this scale.
    static let maxZoom = 7

    /// Colour scheme 2 (RainViewer's "Universal Blue"), smoothed, snow shown.
    static let tileOptions = "2/1_1"

    /// One radar frame.
    struct Frame: Decodable, Equatable {
        /// When the radar scan was taken, Unix seconds.
        let time: TimeInterval
        /// Path to append to the host, e.g. "/v2/radar/1700000000".
        let path: String
    }

    /// The decoded frame index.
    struct Maps: Decodable, Equatable {
        /// Tile host, e.g. "https://tilecache.rainviewer.com".
        let host: String
        /// The radar section.
        let radar: Radar

        /// RainViewer's `radar` object.
        struct Radar: Decodable, Equatable {
            /// Past frames, oldest first.
            let past: [Frame]
        }
    }

    /// The session requests go through (injectable for tests).
    var session: URLSession = .shared

    /// Fetches the frame index.
    ///
    /// - Returns: The host and past frames.
    /// - Throws: URL loading or decoding errors.
    func fetchMaps() async throws -> Maps {
        let (data, _) = try await session.data(from: Self.mapsURL)
        return try JSONDecoder().decode(Maps.self, from: data)
    }

    /// The tile URL template for one frame, in MapKit's `{z}/{x}/{y}` form.
    ///
    /// - Parameters:
    ///   - host: `Maps.host`.
    ///   - frame: The frame.
    /// - Returns: The URL template string for 256-pixel tiles.
    static func tileTemplate(host: String, frame: Frame) -> String {
        "\(host)\(frame.path)/256/{z}/{x}/{y}/\(tileOptions).png"
    }
}
