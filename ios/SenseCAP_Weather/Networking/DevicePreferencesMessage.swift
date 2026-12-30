// ios/SenseCAP_Weather/Networking/DevicePreferencesMessage.swift
//
// Purpose:
//   The display settings sent to a reTerminal E1002 while pairing.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import Foundation

/// Builds the "sensecap-prefs" message, which gives a reTerminal E1002 this
/// app's display settings, since the device has no settings screen of its own.
/// The firmware's seeed_studio/shared/epaper_app/model/prefs.c reads it. An Indicator is
/// never sent one: its settings are its own.
enum DevicePreferencesMessage {
    /// The firmware's endpoint for this message.
    static let endpointName = "sensecap-prefs"

    /// Largest message sent, in bytes. Bluetooth allows 512 per value; this leaves some room.
    static let maximumBytes = 480

    /// Collects the saved settings.
    /// - Parameter defaults: Where the app's settings are kept.
    /// - Returns: The message's fields; settings the user never changed have the app's defaults.
    static func fields(from defaults: UserDefaults = .standard) -> [String: String] {
        [
            "temperature": defaults.string(forKey: UnitPreferenceKeys.temperature) ?? UnitPreferenceKeys.defaultTemperature.rawValue,
            "pressure": defaults.string(forKey: UnitPreferenceKeys.pressure) ?? UnitPreferenceKeys.defaultPressure.rawValue,
            "speed": defaults.string(forKey: UnitPreferenceKeys.speed) ?? UnitPreferenceKeys.defaultSpeed.rawValue,
            "rain": defaults.string(forKey: UnitPreferenceKeys.rain) ?? UnitPreferenceKeys.defaultRain.rawValue,
            "tileOrder": defaults.string(forKey: TileOrder.storageKey) ?? "",
            "hiddenTiles": defaults.string(forKey: TileOrder.hiddenStorageKey) ?? "",
            "forecastModel": defaults.string(forKey: ForecastModel.storageKey) ?? ForecastModel.defaultStorageValue,
            "windArrowConvention": defaults.string(forKey: WindArrowConvention.storageKey) ?? WindArrowConvention.defaultStorageValue,
        ]
    }

    /// Encodes the fields as JSON. If that's too big, drops IDs from the end of
    /// the tile order, then of the hidden tiles, until it fits: the last tiles
    /// matter least, and the device puts unlisted ones last anyway.
    /// - Parameter fields: The message's fields, from `fields(from:)`.
    /// - Returns: At most `maximumBytes` bytes, or nil if it can't be made to fit.
    static func encode(_ fields: [String: String]) -> Data? {
        var fields = fields
        while true {
            guard let data = try? JSONSerialization.data(withJSONObject: fields, options: .sortedKeys) else { return nil }
            if data.count <= maximumBytes { return data }
            guard let key = ["tileOrder", "hiddenTiles"].first(where: { fields[$0]?.isEmpty == false }) else { return nil }
            fields[key] = TileOrder.encode(Array(TileOrder.decode(fields[key] ?? "").dropLast()))
        }
    }
}
