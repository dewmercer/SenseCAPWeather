// macos/SenseCAP_Weather/Models/ForecastModel.swift
// Purpose:
//   The user's choice of forecast source: Automatic (NWS first, Open-Meteo as
//   fallback) or one specific Open-Meteo weather model.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import Foundation

/// Which weather model supplies forecasts. `.automatic` keeps the long-standing
/// behaviour (NWS, then Open-Meteo); every other case bypasses NWS and asks
/// Open-Meteo for that model. NWS alerts are unaffected by this choice.
enum ForecastModel: String, CaseIterable, Identifiable {
    /// NWS first, Open-Meteo "best match" as the fallback.
    case automatic
    /// Open-Meteo's own best-match blend for the location.
    case bestMatch = "best_match"
    /// ECMWF IFS (European Centre for Medium-Range Weather Forecasts).
    case ecmwf = "ecmwf_ifs025"
    /// NOAA GFS.
    case gfs = "gfs_seamless"
    /// DWD ICON.
    case icon = "icon_seamless"
    /// Environment Canada GEM.
    case gem = "gem_seamless"
    /// Météo-France.
    case meteoFrance = "meteofrance_seamless"
    /// UK Met Office.
    case ukmo = "ukmo_seamless"
    /// Japan Meteorological Agency.
    case jma = "jma_seamless"

    /// `Identifiable` conformance: the raw storage string.
    var id: String { rawValue }

    /// The settings key (UserDefaults / `@AppStorage`) this choice is stored under. Shared with the other platforms.
    static let storageKey = "forecastModel"

    /// The default raw value for `@AppStorage`.
    static let defaultStorageValue = ForecastModel.automatic.rawValue

    /// The string persisted for this choice.
    var storageValue: String { rawValue }

    /// Parses a persisted string.
    ///
    /// - Parameter raw: The stored string; may be empty, missing a model that was since removed, or garbage.
    /// - Returns: The matching model, or `.automatic` if `raw` isn't recognised.
    static func fromStorage(_ raw: String) -> ForecastModel {
        ForecastModel(rawValue: raw) ?? .automatic
    }

    /// The value for Open-Meteo's `models` query parameter, or nil for `.automatic` (which doesn't call Open-Meteo first).
    var openMeteoID: String? {
        self == .automatic ? nil : rawValue
    }

    /// The name shown in Settings and the forecast caption. Model names are proper names and aren't translated; only "Automatic" is.
    var displayName: String {
        switch self {
        case .automatic: return String(localized: "Automatic (NWS, then Open-Meteo)")
        case .bestMatch: return "Open-Meteo Best Match"
        case .ecmwf: return "ECMWF IFS"
        case .gfs: return "NOAA GFS"
        case .icon: return "DWD ICON"
        case .gem: return "Environment Canada GEM"
        case .meteoFrance: return "Météo-France"
        case .ukmo: return "UK Met Office"
        case .jma: return "JMA"
        }
    }
}
