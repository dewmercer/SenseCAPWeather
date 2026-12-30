// windows/SenseCAP_Weather/Formatting/UnitPreferences.cs
//
// Purpose:
//   The selectable temperature, pressure, speed and rain units, their defaults, and
//   formatting of readings in the chosen units.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

using System.Globalization;
using SenseCAP_Weather.Support;

namespace SenseCAP_Weather.Formatting;

/// <summary>
/// User-selectable display unit for Temperature (measurement_id
/// "4097"). SenseCAP's own raw unit is Celsius, so <see cref="Celsius"/> is
/// a pass-through and <see cref="Fahrenheit"/> is the only real conversion.
/// </summary>
public enum TemperatureUnit
{
    /// <summary>Degrees Celsius.</summary>
    Celsius,
    /// <summary>Degrees Fahrenheit.</summary>
    Fahrenheit,
}

/// <summary>
/// User-selectable display unit for Barometric Pressure (measurement_id
/// "4101"). SenseCAP's own raw unit is pascals; every case here is a
/// conversion away from it (Pa itself isn't offered as a display option).
/// </summary>
public enum PressureUnit
{
    /// <summary>Inches of mercury.</summary>
    InHg,
    /// <summary>Millimeters of mercury.</summary>
    MmHg,
    /// <summary>Hectopascals.</summary>
    HPa,
}

/// <summary>
/// User-selectable display unit for Wind Speed / Peak Wind Gust
/// (measurement_ids "4105"/"4191"). SenseCAP's own raw unit is
/// meters/second, so <see cref="MetersPerSecond"/> is a pass-through.
/// </summary>
public enum SpeedUnit
{
    /// <summary>Meters per second.</summary>
    MetersPerSecond,
    /// <summary>Knots.</summary>
    Knots,
    /// <summary>Miles per hour.</summary>
    Mph,
    /// <summary>Kilometers per hour.</summary>
    Kph,
    /// <summary>Smoots per fortnight — a whimsical option (the smoot is Oliver R. Smoot's height, used since 1958 to mark off Cambridge, Massachusetts's Harvard Bridge: https://en.wikipedia.org/wiki/Smoot; a fortnight is 14 days), included alongside the serious units above by request.</summary>
    SmootsPerFortnight,
}

/// <summary>Extension helpers for the three unit enums above — label/symbol/conversion, plus the alphabetically-sorted picker ordering UnitsSettingsView uses.</summary>
public static class UnitExtensions
{
    /// <summary>Label shown in the unit picker.</summary>
    /// <param name="unit">The unit.</param>
    /// <returns>The localized label.</returns>
    /// <exception cref="ArgumentOutOfRangeException">When <paramref name="unit"/> is not a defined value.</exception>
    public static string Label(this TemperatureUnit unit) => unit switch
    {
        TemperatureUnit.Celsius => Loc.T("Celsius (°C)"),
        TemperatureUnit.Fahrenheit => Loc.T("Fahrenheit (°F)"),
        _ => throw new ArgumentOutOfRangeException(nameof(unit)),
    };

    /// <summary>Short unit suffix shown alongside a formatted value.</summary>
    /// <param name="unit">The unit.</param>
    /// <returns>The suffix.</returns>
    /// <exception cref="ArgumentOutOfRangeException">When <paramref name="unit"/> is not a defined value.</exception>
    public static string Symbol(this TemperatureUnit unit) => unit switch
    {
        TemperatureUnit.Celsius => "°C",
        TemperatureUnit.Fahrenheit => "°F",
        _ => throw new ArgumentOutOfRangeException(nameof(unit)),
    };

    /// <summary>Converts a raw Celsius value (SenseCAP's own unit) to this unit.</summary>
    /// <param name="unit">The unit to convert to.</param>
    /// <param name="celsius">Temperature in degrees Celsius.</param>
    /// <returns>The value in <paramref name="unit"/>.</returns>
    /// <exception cref="ArgumentOutOfRangeException">When <paramref name="unit"/> is not a defined value.</exception>
    public static double Convert(this TemperatureUnit unit, double celsius) => unit switch
    {
        TemperatureUnit.Celsius => celsius,
        TemperatureUnit.Fahrenheit => UnitConversion.CelsiusToFahrenheit(celsius),
        _ => throw new ArgumentOutOfRangeException(nameof(unit)),
    };

    /// <summary>Label shown in the unit picker.</summary>
    /// <param name="unit">The unit.</param>
    /// <returns>The localized label.</returns>
    /// <exception cref="ArgumentOutOfRangeException">When <paramref name="unit"/> is not a defined value.</exception>
    public static string Label(this PressureUnit unit) => unit switch
    {
        PressureUnit.InHg => Loc.T("Inches of Mercury (inHg)"),
        PressureUnit.MmHg => Loc.T("Millimeters of Mercury (mmHg)"),
        PressureUnit.HPa => Loc.T("Hectopascals (hPa)"),
        _ => throw new ArgumentOutOfRangeException(nameof(unit)),
    };

    /// <summary>Short unit suffix shown alongside a formatted value.</summary>
    /// <param name="unit">The unit.</param>
    /// <returns>The suffix.</returns>
    /// <exception cref="ArgumentOutOfRangeException">When <paramref name="unit"/> is not a defined value.</exception>
    public static string Symbol(this PressureUnit unit) => unit switch
    {
        PressureUnit.InHg => "inHg",
        PressureUnit.MmHg => "mmHg",
        PressureUnit.HPa => "hPa",
        _ => throw new ArgumentOutOfRangeException(nameof(unit)),
    };

    /// <summary>Converts a raw pascal value (SenseCAP's own unit) to this unit.</summary>
    /// <param name="unit">The unit to convert to.</param>
    /// <param name="pascals">Pressure in pascals.</param>
    /// <returns>The value in <paramref name="unit"/>.</returns>
    /// <exception cref="ArgumentOutOfRangeException">When <paramref name="unit"/> is not a defined value.</exception>
    public static double Convert(this PressureUnit unit, double pascals) => unit switch
    {
        PressureUnit.InHg => UnitConversion.PascalsToInHg(pascals),
        PressureUnit.MmHg => UnitConversion.PascalsToMmHg(pascals),
        PressureUnit.HPa => UnitConversion.PascalsToHPa(pascals),
        _ => throw new ArgumentOutOfRangeException(nameof(unit)),
    };

    /// <summary>Label shown in the unit picker.</summary>
    /// <param name="unit">The unit.</param>
    /// <returns>The localized label.</returns>
    /// <exception cref="ArgumentOutOfRangeException">When <paramref name="unit"/> is not a defined value.</exception>
    public static string Label(this SpeedUnit unit) => unit switch
    {
        SpeedUnit.MetersPerSecond => Loc.T("Meters/Second (m/s)"),
        SpeedUnit.Knots => Loc.T("Knots (kn)"),
        SpeedUnit.Mph => Loc.T("Miles/Hour (mph)"),
        SpeedUnit.Kph => Loc.T("Kilometers/Hour (km/h)"),
        SpeedUnit.SmootsPerFortnight => Loc.T("Smoots/Fortnight (s/f)"),
        _ => throw new ArgumentOutOfRangeException(nameof(unit)),
    };

    /// <summary>Short unit suffix shown alongside a formatted value.</summary>
    /// <param name="unit">The unit.</param>
    /// <returns>The suffix.</returns>
    /// <exception cref="ArgumentOutOfRangeException">When <paramref name="unit"/> is not a defined value.</exception>
    public static string Symbol(this SpeedUnit unit) => unit switch
    {
        SpeedUnit.MetersPerSecond => "m/s",
        SpeedUnit.Knots => "kn",
        SpeedUnit.Mph => "mph",
        SpeedUnit.Kph => "km/h",
        SpeedUnit.SmootsPerFortnight => "s/f",
        _ => throw new ArgumentOutOfRangeException(nameof(unit)),
    };

    /// <summary>Converts a raw meters/second value (SenseCAP's own unit) to this unit.</summary>
    /// <param name="unit">The unit to convert to.</param>
    /// <param name="metersPerSecond">Speed in meters per second.</param>
    /// <returns>The value in <paramref name="unit"/>.</returns>
    /// <exception cref="ArgumentOutOfRangeException">When <paramref name="unit"/> is not a defined value.</exception>
    public static double Convert(this SpeedUnit unit, double metersPerSecond) => unit switch
    {
        SpeedUnit.MetersPerSecond => metersPerSecond,
        SpeedUnit.Knots => UnitConversion.MpsToKnots(metersPerSecond),
        SpeedUnit.Mph => UnitConversion.MpsToMph(metersPerSecond),
        SpeedUnit.Kph => UnitConversion.MpsToKph(metersPerSecond),
        SpeedUnit.SmootsPerFortnight => UnitConversion.MpsToSmootsPerFortnight(metersPerSecond),
        _ => throw new ArgumentOutOfRangeException(nameof(unit)),
    };

    /// <summary><see cref="TemperatureUnit"/>'s cases sorted alphabetically by <see cref="Label(TemperatureUnit)"/> — what UnitsSettingsView's pickers actually iterate, so adding a new case never has to worry about where in the (otherwise meaningful) declaration order it goes.</summary>
    public static readonly IReadOnlyList<TemperatureUnit> TemperatureUnitsSortedByLabel =
        Enum.GetValues<TemperatureUnit>().OrderBy(u => u.Label(), StringComparer.Create(CultureInfo.CurrentCulture, ignoreCase: true)).ToList();

    /// <summary><see cref="PressureUnit"/>'s cases sorted alphabetically by label.</summary>
    public static readonly IReadOnlyList<PressureUnit> PressureUnitsSortedByLabel =
        Enum.GetValues<PressureUnit>().OrderBy(u => u.Label(), StringComparer.Create(CultureInfo.CurrentCulture, ignoreCase: true)).ToList();

    /// <summary><see cref="SpeedUnit"/>'s cases sorted alphabetically by label.</summary>
    public static readonly IReadOnlyList<SpeedUnit> SpeedUnitsSortedByLabel =
        Enum.GetValues<SpeedUnit>().OrderBy(u => u.Label(), StringComparer.Create(CultureInfo.CurrentCulture, ignoreCase: true)).ToList();
}

/// <summary>Display unit for rain ("4113"/"4213"). SenseCAP reports millimeters; a smoot is 1.7018 m.</summary>
public enum RainUnit
{
    /// <summary>Millimeters, SenseCAP's own unit.</summary>
    Mm,

    /// <summary>Inches.</summary>
    Inches,

    /// <summary>Smoots.</summary>
    Smoots,
}

/// <summary>Conversion and formatting for <see cref="RainUnit"/>.</summary>
public static class RainUnitExtensions
{
    /// <summary>The suffix shown after a value and in the picker, the same in every language.</summary>
    /// <param name="unit">The unit.</param>
    /// <returns>"mm", "in" or "smoots".</returns>
    /// <exception cref="ArgumentOutOfRangeException">When <paramref name="unit"/> is not a defined value.</exception>
    public static string Symbol(this RainUnit unit) => unit switch
    {
        RainUnit.Mm => "mm",
        RainUnit.Inches => "in",
        RainUnit.Smoots => "smoots",
        _ => throw new ArgumentOutOfRangeException(nameof(unit)),
    };

    /// <summary>Converts raw millimeters to this unit.</summary>
    /// <param name="unit">The unit to convert to.</param>
    /// <param name="millimeters">Rain in mm (or mm per hour).</param>
    /// <returns>The unrounded value in <paramref name="unit"/>.</returns>
    /// <exception cref="ArgumentOutOfRangeException">When <paramref name="unit"/> is not a defined value.</exception>
    public static double Convert(this RainUnit unit, double millimeters) => unit switch
    {
        RainUnit.Mm => millimeters,
        RainUnit.Inches => millimeters / 25.4,
        RainUnit.Smoots => millimeters / 1701.8,
        _ => throw new ArgumentOutOfRangeException(nameof(unit)),
    };

    /// <summary>Formats a value already in this unit, without the suffix, with enough decimals that one 0.254 mm bucket tip is visible.</summary>
    /// <param name="unit">The value's unit.</param>
    /// <param name="value">The converted value.</param>
    /// <returns>The number, with a "." separator.</returns>
    public static string Number(this RainUnit unit, double value) => value.ToString(
        unit switch { RainUnit.Inches => "F2", RainUnit.Smoots => "F5", _ => "F1" }, CultureInfo.InvariantCulture);
}

/// <summary>
/// The defaults every unit preference starts at: the units usual in the
/// user's region (see <see cref="UnitPreferences.Usual"/>). Mirrors UnitPreferenceKeys' defaults in the iOS/macOS apps
/// (there, also the persisted <c>@AppStorage</c> key names — this port's
/// equivalent persistence lives in <c>Models.AppSettings</c> instead).
/// </summary>
public static class UnitPreferenceDefaults
{
    /// <summary>Default temperature unit.</summary>
    public static readonly TemperatureUnit Temperature = UnitPreferences.Default.Temperature;
    /// <summary>Default pressure unit.</summary>
    public static readonly PressureUnit Pressure = UnitPreferences.Default.Pressure;
    /// <summary>Default speed unit.</summary>
    public static readonly SpeedUnit Speed = UnitPreferences.Default.Speed;
    /// <summary>Default rain unit.</summary>
    public static readonly RainUnit Rain = UnitPreferences.Default.Rain;
}

/// <summary>
/// The three unit choices bundled together — a convenience for call sites
/// (<see cref="ReadingFormatter"/>) that need all three at once rather than
/// one preference value apiece.
/// </summary>
/// <param name="Temperature">The selected temperature unit.</param>
/// <param name="Pressure">The selected pressure unit.</param>
/// <param name="Speed">The selected wind-speed unit.</param>
/// <param name="Rain">The selected rain unit.</param>
public sealed record UnitPreferences(TemperatureUnit Temperature, PressureUnit Pressure, SpeedUnit Speed, RainUnit Rain = RainUnit.Mm)
{
    /// <summary>Units for a region that isn't a country, as on the web page and the displays.</summary>
    public static readonly UnitPreferences Fallback = new(TemperatureUnit.Celsius, PressureUnit.MmHg, SpeedUnit.Knots, RainUnit.Mm);

    /// <summary>The units used until the user chooses: the usual ones for the region set in Windows.</summary>
    public static readonly UnitPreferences Default = Usual(RegionInfo.CurrentRegion.TwoLetterISORegionName);

    /// <summary>The units usual for weather in a country, from Unicode CLDR's unit preferences; .NET itself only knows whether a region is metric.</summary>
    /// <param name="region">A two-letter ISO 3166 country code in capitals, or anything else for none ("IV" is .NET's invariant region).</param>
    /// <returns>The country's units, or <see cref="Fallback"/> when it isn't a country.</returns>
    public static UnitPreferences Usual(string region)
    {
        if (region.Length != 2 || region == "IV")
        {
            return Fallback;
        }
        return new UnitPreferences(
            region is "BS" or "BZ" or "KY" or "PR" or "PW" or "US" ? TemperatureUnit.Fahrenheit : TemperatureUnit.Celsius,
            region switch
            {
                "US" => PressureUnit.InHg,
                "MX" or "RU" => PressureUnit.MmHg,
                _ => PressureUnit.HPa,
            },
            region switch
            {
                "GB" or "US" => SpeedUnit.Mph,
                "CN" or "DK" or "FI" or "JP" or "KR" or "NO" or "PL" or "RU" or "SE" or "UA" => SpeedUnit.MetersPerSecond,
                _ => SpeedUnit.Kph,
            },
            region == "US" ? RainUnit.Inches : RainUnit.Mm);
    }
}

/// <summary>
/// Per-measurement display string for the "latest reading" tiles — mirrors
/// MEASUREMENT_FORMATTERS in _weather_readings.py, parameterized by the
/// caller's current <see cref="UnitPreferences"/> (Settings screen) rather
/// than a single hardcoded unit per measurement.
/// </summary>
public static class ReadingFormatter
{
    /// <summary>
    /// Builds the display string for one reading's tile.
    /// </summary>
    /// <param name="measurementID">SenseCAP measurement_id string identifying the reading type; determines which conversion (if any) is applied.</param>
    /// <param name="value">The raw measurement value, in SenseCAP's own unit.</param>
    /// <param name="unit">SenseCAP's own unit string, used for measurements with no registered conversion.</param>
    /// <param name="preferences">The user's currently-selected display units.</param>
    /// <returns>e.g. "69.8 °F" for temperature, "29.92 inHg" for pressure, "5.2 kn" for wind speed/gust (all per <paramref name="preferences"/>), or "&lt;value&gt; &lt;unit&gt;" for anything else.</returns>
    public static string DisplayString(string measurementID, double value, string unit, UnitPreferences preferences) => measurementID switch
    {
        "4097" => $"{FormatValue(preferences.Temperature.Convert(value))} {preferences.Temperature.Symbol()}",
        "4101" => $"{FormatValue(preferences.Pressure.Convert(value))} {preferences.Pressure.Symbol()}",
        "4105" or "4191" => $"{FormatValue(preferences.Speed.Convert(value))} {preferences.Speed.Symbol()}",
        // Rainfall (hourly) / Rain (Last 24h): fixed decimal places per unit,
        // as "g6" would render a long tail of false precision.
        "4113" or "4213" => $"{preferences.Rain.Number(preferences.Rain.Convert(value))} {ChartValue(measurementID, value, unit, preferences).Unit}",
        _ => unit.Length == 0 ? FormatValue(value) : $"{FormatValue(value)} {unit}",
    };

    /// <summary>
    /// A single numeric value + its display unit, for the history chart.
    /// Mirrors MEASUREMENT_VALUE_CONVERTERS in _weather_readings.py, also
    /// parameterized by <paramref name="preferences"/>.
    /// </summary>
    /// <param name="measurementID">SenseCAP measurement_id string identifying the reading type; determines which conversion (if any) is applied.</param>
    /// <param name="rawValue">The raw measurement value, in SenseCAP's own unit.</param>
    /// <param name="fallbackUnit">Unit string to report when <paramref name="measurementID"/> has no registered converter (<paramref name="rawValue"/> is then used as-is).</param>
    /// <param name="preferences">The user's currently-selected display units.</param>
    /// <returns>A <c>(value, unit)</c> tuple: the converted value and its display unit, or <c>(rawValue, fallbackUnit)</c> when unconverted.</returns>
    public static (double Value, string Unit) ChartValue(string measurementID, double rawValue, string fallbackUnit, UnitPreferences preferences) => measurementID switch
    {
        "4097" => (preferences.Temperature.Convert(rawValue), preferences.Temperature.Symbol()),
        "4101" => (preferences.Pressure.Convert(rawValue), preferences.Pressure.Symbol()),
        "4105" or "4191" => (preferences.Speed.Convert(rawValue), preferences.Speed.Symbol()),
        "4113" or "4213" => (preferences.Rain.Convert(rawValue),
            preferences.Rain.Symbol() + (fallbackUnit.EndsWith("/hour", StringComparison.Ordinal) ? "/hour" : "")),
        _ => (rawValue, fallbackUnit),
    };

    /// <summary>
    /// Trims to a sane number of decimals without dropping meaningful
    /// precision, matching Python's <c>f"{value:g}"</c> used throughout the
    /// web app exactly, so one reading renders identically in both places.
    ///
    /// .NET's "g6" and C/Python's <c>%g</c> specify the same thing — 6
    /// significant digits, insignificant trailing zeros dropped, and the
    /// switch to exponential notation at the same exponent thresholds
    /// (&lt; -4, or &gt;= 6) — so this is the match rather than an
    /// approximation of one. An earlier version hand-rolled "whole number,
    /// else 2 decimal places" instead, which quietly disagreed with the web
    /// dashboard in both directions: it truncated a 0.254 mm rainfall
    /// reading to "0.25", and rendered 12345.678 as "12345.68" where the web
    /// showed "12345.7". <see cref="CultureInfo.InvariantCulture"/> keeps the
    /// separator a "." on a machine whose locale would otherwise use ",".
    /// </summary>
    /// <param name="value">The numeric value to format.</param>
    /// <returns><paramref name="value"/> rendered to 6 significant digits, trailing zeros trimmed.</returns>
    public static string FormatValue(double value) => value.ToString("g6", CultureInfo.InvariantCulture);
}
