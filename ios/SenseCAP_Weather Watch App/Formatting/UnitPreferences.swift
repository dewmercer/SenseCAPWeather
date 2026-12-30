// ios/SenseCAP_Weather Watch App/Formatting/UnitPreferences.swift
//
// Purpose:
//   The selectable display units (temperature, pressure, speed, rain) with their
//   labels, symbols and conversions, the UserDefaults keys and defaults they are
//   stored under, and the UnitPreferences bundle of all four choices.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import Foundation

/// Adopted by TemperatureUnit/PressureUnit/SpeedUnit/RainUnit so `allCasesSortedByLabel`
/// below can be shared rather than reimplemented per enum. `CaseIterable`'s
/// own `allCases` lists cases in declaration order (raw-passthrough case
/// first, by convention in this file) — UnitsSettingsView wants each
/// category's Picker rows sorted alphabetically instead, independent of
/// that declaration order.
protocol LabeledUnit {
    /// Label shown in the unit picker.
    var label: String { get }
}

/// Label-sorted case listing for the unit enums.
extension CaseIterable where Self: LabeledUnit {
    /// `allCases`, sorted alphabetically by `label` — what UnitsSettingsView's
    /// Pickers actually iterate, so adding a new case never has to worry
    /// about where in the (otherwise meaningful) declaration order it goes.
    /// Case-insensitive (`localizedCaseInsensitiveCompare`, not a plain `<`):
    /// every label here happens to start with a capital letter today, but a
    /// plain `<` sorts by raw Unicode scalar value, where every uppercase
    /// letter sorts before every lowercase one — a future label that
    /// doesn't start capitalized (or one with a lowercase word earlier in
    /// its sort-deciding position) would otherwise land in the wrong spot.
    static var allCasesSortedByLabel: [Self] {
        allCases.sorted { $0.label.localizedCaseInsensitiveCompare($1.label) == .orderedAscending }
    }
}

/// User-selectable display unit for Temperature (measurement_id
/// "4097"). SenseCAP's own raw unit is Celsius, so `.celsius` is a
/// pass-through and `.fahrenheit` is the only real conversion.
enum TemperatureUnit: String, CaseIterable, Identifiable, Codable, LabeledUnit {
    /// Degrees Celsius (SenseCAP's raw unit) or degrees Fahrenheit.
    case celsius, fahrenheit

    /// Stable identity for `ForEach`/`Picker`: the raw value.
    var id: String { rawValue }

    /// Label shown in the unit picker, in the user's language.
    var label: String {
        switch self {
        case .celsius: return String(localized: "Celsius (°C)", comment: "Unit picker option")
        case .fahrenheit: return String(localized: "Fahrenheit (°F)", comment: "Unit picker option")
        }
    }

    /// Short unit suffix shown alongside a formatted value.
    var symbol: String {
        switch self {
        case .celsius: return "°C"
        case .fahrenheit: return "°F"
        }
    }

    /// Converts a raw Celsius value (SenseCAP's own unit) to this unit.
    ///
    /// - Parameter celsius: Temperature in degrees Celsius.
    /// - Returns: The value in this unit.
    func convert(celsius: Double) -> Double {
        switch self {
        case .celsius: return celsius
        case .fahrenheit: return UnitConversion.celsiusToFahrenheit(celsius)
        }
    }
}

/// User-selectable display unit for Barometric Pressure (measurement_id
/// "4101"). SenseCAP's own raw unit is pascals; every case here is a
/// conversion away from it (Pa itself isn't offered as a display option).
enum PressureUnit: String, CaseIterable, Identifiable, Codable, LabeledUnit {
    /// Inches of mercury, millimetres of mercury, or hectopascals.
    case inHg, mmHg, hPa

    /// Stable identity for `ForEach`/`Picker`: the raw value.
    var id: String { rawValue }

    /// Label shown in the unit picker.
    var label: String {
        switch self {
        case .inHg: return String(localized: "Inches of Mercury (inHg)", comment: "Unit picker option")
        case .mmHg: return String(localized: "Millimeters of Mercury (mmHg)", comment: "Unit picker option")
        case .hPa: return String(localized: "Hectopascals (hPa)", comment: "Unit picker option")
        }
    }

    /// Short unit suffix shown alongside a formatted value.
    var symbol: String {
        switch self {
        case .inHg: return "inHg"
        case .mmHg: return "mmHg"
        case .hPa: return "hPa"
        }
    }

    /// Converts a raw pascal value (SenseCAP's own unit) to this unit.
    ///
    /// - Parameter pascals: Pressure in pascals.
    /// - Returns: The value in this unit.
    func convert(pascals: Double) -> Double {
        switch self {
        case .inHg: return UnitConversion.pascalsToInHg(pascals)
        case .mmHg: return UnitConversion.pascalsToMmHg(pascals)
        case .hPa: return UnitConversion.pascalsToHPa(pascals)
        }
    }
}

/// User-selectable display unit for Wind Speed / Peak Wind Gust
/// (measurement_ids "4105"/"4191"). SenseCAP's own raw unit is
/// meters/second, so `.metersPerSecond` is a pass-through.
enum SpeedUnit: String, CaseIterable, Identifiable, Codable, LabeledUnit {
    /// Metres/second (SenseCAP's raw unit), knots, miles/hour, or kilometres/hour.
    case metersPerSecond, knots, mph, kph
    /// Smoots per fortnight — a whimsical option (the smoot is Oliver R.
    /// Smoot's height, used since 1958 to mark off Cambridge, Massachusetts's
    /// Harvard Bridge: https://en.wikipedia.org/wiki/Smoot; a fortnight is
    /// 14 days), included alongside the serious units above by request.
    case smootsPerFortnight

    /// Stable identity for `ForEach`/`Picker`: the raw value.
    var id: String { rawValue }

    /// Label shown in the unit picker.
    var label: String {
        switch self {
        case .metersPerSecond: return String(localized: "Meters/Second (m/s)", comment: "Unit picker option")
        case .knots: return String(localized: "Knots (kn)", comment: "Unit picker option")
        case .mph: return String(localized: "Miles/Hour (mph)", comment: "Unit picker option")
        case .kph: return String(localized: "Kilometers/Hour (km/h)", comment: "Unit picker option")
        case .smootsPerFortnight: return String(localized: "Smoots/Fortnight (s/f)", comment: "Unit picker option")
        }
    }

    /// Short unit suffix shown alongside a formatted value.
    var symbol: String {
        switch self {
        case .metersPerSecond: return "m/s"
        case .knots: return "kn"
        case .mph: return "mph"
        case .kph: return "km/h"
        case .smootsPerFortnight: return "s/f"
        }
    }

    /// Converts a raw meters/second value (SenseCAP's own unit) to this unit.
    ///
    /// - Parameter metersPerSecond: Speed in meters per second.
    /// - Returns: The value in this unit.
    func convert(metersPerSecond: Double) -> Double {
        switch self {
        case .metersPerSecond: return metersPerSecond
        case .knots: return UnitConversion.mpsToKnots(metersPerSecond)
        case .mph: return UnitConversion.mpsToMph(metersPerSecond)
        case .kph: return UnitConversion.mpsToKph(metersPerSecond)
        case .smootsPerFortnight: return UnitConversion.mpsToSmootsPerFortnight(metersPerSecond)
        }
    }
}

/// User-selectable display unit for rain (measurement_ids "4113"/"4213").
/// SenseCAP's own raw unit is millimeters, so `.mm` is a pass-through.
enum RainUnit: String, CaseIterable, Identifiable, Codable, LabeledUnit {
    /// Millimetres (SenseCAP's raw unit), inches (raw value "in"), or smoots.
    case mm, inches = "in", smoots

    /// Stable identity for `ForEach`/`Picker`: the raw value.
    var id: String { rawValue }

    /// Label shown in the unit picker: the symbols, the same in every language.
    var label: String { symbol }

    /// Short unit suffix shown alongside a formatted value.
    var symbol: String { rawValue }

    /// Millimeters in one of this unit. A smoot is 1.7018 m.
    private var millimetersPerUnit: Double {
        switch self {
        case .mm: return 1
        case .inches: return 25.4
        case .smoots: return 1701.8
        }
    }

    /// Decimal places shown — enough that one 0.254 mm bucket tip is visible.
    var decimals: Int {
        switch self {
        case .mm: return 1
        case .inches: return 2
        case .smoots: return 5
        }
    }

    /// Converts a raw millimeter value (SenseCAP's own unit) to this unit.
    ///
    /// - Parameter millimeters: Rain in mm (or mm per hour).
    /// - Returns: The unrounded value in this unit.
    func convert(millimeters: Double) -> Double {
        millimeters / millimetersPerUnit
    }

    /// Formats a value already in this unit, without the suffix.
    ///
    /// - Parameter value: The converted value.
    /// - Returns: `value` with `decimals` decimal places.
    func number(_ value: Double) -> String {
        String(format: "%.\(decimals)f", value)
    }

    /// Converts and formats a raw millimeter value with its suffix.
    ///
    /// - Parameter millimeters: Rain in mm.
    /// - Returns: e.g. "3.0 mm", "0.12 in" or "0.00179 smoots".
    func text(millimeters: Double) -> String {
        "\(number(convert(millimeters: millimeters))) \(symbol)"
    }
}

/// The `@AppStorage` keys the unit pickers (DashboardView's overflow
/// menu) are persisted under, plus the defaults every `@AppStorage`
/// declaration below uses: the units usual in the user's region (see
/// `UnitPreferences.usual(for:)`). Declared once
/// here and reused by every `@AppStorage(UnitPreferenceKeys.temperature)`
/// etc. declaration (DashboardView, TileView, HistoryChartView,
/// SenseCAP_WeatherApp) — SwiftUI's `@AppStorage` reads/writes the same
/// underlying UserDefaults value across every property declared with the
/// same key, the same pattern this app already uses for "appTheme".
enum UnitPreferenceKeys {
    /// UserDefaults key for the `TemperatureUnit` raw value.
    static let temperature = "unitTemperature"
    /// UserDefaults key for the `PressureUnit` raw value.
    static let pressure = "unitPressure"
    /// UserDefaults key for the `SpeedUnit` raw value.
    static let speed = "unitSpeed"
    /// UserDefaults key for the `RainUnit` raw value.
    static let rain = "unitRain"

    /// Temperature unit used until the user chooses one.
    static let defaultTemperature = UnitPreferences.default.temperature
    /// Pressure unit used until the user chooses one.
    static let defaultPressure = UnitPreferences.default.pressure
    /// Speed unit used until the user chooses one.
    static let defaultSpeed = UnitPreferences.default.speed
    /// Rain unit used until the user chooses one.
    static let defaultRain = UnitPreferences.default.rain
}

/// The three unit choices bundled together — a convenience for call sites
/// (ReadingFormatter, WatchConnectivityManager) that need all of them at
/// once rather than one `@AppStorage` value apiece.
struct UnitPreferences: Equatable {
    /// Unit temperatures are shown in.
    var temperature: TemperatureUnit
    /// Unit barometric pressure is shown in.
    var pressure: PressureUnit
    /// Unit wind speed and gust are shown in.
    var speed: SpeedUnit
    /// Unit rainfall is shown in.
    var rain: RainUnit = .mm

    /// Units for a locale that names no country, as on the web page and the displays.
    static let fallback = UnitPreferences(temperature: .celsius, pressure: .mmHg, speed: .knots, rain: .mm)

    /// The units used until the user chooses: the usual ones for this device's locale.
    static let `default` = usual(for: .current)

    /// The units usual for weather in a locale's country, from the system's own
    /// tables. They follow the Temperature setting in Language & Region.
    /// - Parameter locale: Any locale.
    /// - Returns: Its units, or `fallback` when it names no country. A unit this
    ///   app doesn't offer (Brazil measures rain in cm) becomes the metric one it does.
    static func usual(for locale: Locale) -> UnitPreferences {
        guard let region = locale.region?.identifier, region.count == 2 else { return fallback }
        let speed: SpeedUnit = switch UnitSpeed(forLocale: locale, usage: .wind) {
        case .milesPerHour: .mph
        case .metersPerSecond: .metersPerSecond
        case .knots: .knots
        default: .kph
        }
        let pressure: PressureUnit = switch UnitPressure(forLocale: locale, usage: .barometric) {
        case .inchesOfMercury: .inHg
        case .millimetersOfMercury: .mmHg
        default: .hPa // or millibars, the same thing
        }
        return UnitPreferences(
            temperature: UnitTemperature(forLocale: locale, usage: .weather) == .fahrenheit ? .fahrenheit : .celsius,
            pressure: pressure,
            speed: speed,
            rain: UnitLength(forLocale: locale, usage: .rainfall) == .inches ? .inches : .mm
        )
    }
}
