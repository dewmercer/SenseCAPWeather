// windows/SenseCAP_Weather/Models/ForecastModel.cs
// Purpose:
//   The user's choice of forecast source: Automatic (NWS first, Open-Meteo as
//   fallback) or one specific Open-Meteo weather model.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

using SenseCAP_Weather.Support;

namespace SenseCAP_Weather.Models;

/// <summary>
/// Which weather model supplies forecasts. <see cref="Automatic"/> keeps the
/// long-standing behaviour (NWS, then Open-Meteo); every other value bypasses
/// NWS and asks Open-Meteo for that model. NWS alerts are unaffected.
/// </summary>
public enum ForecastModel
{
    /// <summary>NWS first, Open-Meteo as the fallback.</summary>
    Automatic,
    /// <summary>Open-Meteo's own best-match blend for the location.</summary>
    BestMatch,
    /// <summary>ECMWF IFS.</summary>
    Ecmwf,
    /// <summary>NOAA GFS.</summary>
    Gfs,
    /// <summary>DWD ICON.</summary>
    Icon,
    /// <summary>Environment Canada GEM.</summary>
    Gem,
    /// <summary>Météo-France.</summary>
    MeteoFrance,
    /// <summary>UK Met Office.</summary>
    Ukmo,
    /// <summary>Japan Meteorological Agency.</summary>
    Jma,
}

/// <summary>Storage, Open-Meteo id and display-name helpers for <see cref="ForecastModel"/>.</summary>
public static class ForecastModelExtensions
{
    /// <summary>
    /// The cross-platform storage string for each model, the same values the
    /// iOS/macOS/Android settings store under the key <c>forecastModel</c>.
    /// </summary>
    private static readonly Dictionary<ForecastModel, string> StorageValues = new()
    {
        [ForecastModel.Automatic] = "automatic",
        [ForecastModel.BestMatch] = "best_match",
        [ForecastModel.Ecmwf] = "ecmwf_ifs025",
        [ForecastModel.Gfs] = "gfs_seamless",
        [ForecastModel.Icon] = "icon_seamless",
        [ForecastModel.Gem] = "gem_seamless",
        [ForecastModel.MeteoFrance] = "meteofrance_seamless",
        [ForecastModel.Ukmo] = "ukmo_seamless",
        [ForecastModel.Jma] = "jma_seamless",
    };

    /// <summary>The string persisted for a model.</summary>
    /// <param name="model">The model to persist.</param>
    /// <returns>Its storage string, e.g. "ecmwf_ifs025".</returns>
    /// <exception cref="KeyNotFoundException">When <paramref name="model"/> is not a defined <see cref="ForecastModel"/> value.</exception>
    public static string ToStorage(this ForecastModel model) => StorageValues[model];

    /// <summary>Parses a persisted string.</summary>
    /// <param name="raw">The stored string; may be null, empty, or a model that was since removed.</param>
    /// <returns>The matching model, or <see cref="ForecastModel.Automatic"/> if <paramref name="raw"/> isn't recognised.</returns>
    public static ForecastModel FromStorage(string? raw) =>
        StorageValues.FirstOrDefault(kv => kv.Value == raw, new(ForecastModel.Automatic, "")).Key;

    /// <summary>The value for Open-Meteo's <c>models</c> parameter.</summary>
    /// <param name="model">The model.</param>
    /// <returns>The id, or null for <see cref="ForecastModel.Automatic"/> (which tries NWS first).</returns>
    /// <exception cref="KeyNotFoundException">When <paramref name="model"/> is not <see cref="ForecastModel.Automatic"/> and not a defined value.</exception>
    public static string? OpenMeteoId(this ForecastModel model) =>
        model == ForecastModel.Automatic ? null : StorageValues[model];

    /// <summary>The name shown in Settings and the forecast caption. Model names are proper names and aren't translated; only "Automatic" is.</summary>
    /// <param name="model">The model.</param>
    /// <returns>Its display name.</returns>
    public static string DisplayName(this ForecastModel model) => model switch
    {
        ForecastModel.Automatic => Loc.T("Automatic (NWS, then Open-Meteo)"),
        ForecastModel.BestMatch => "Open-Meteo Best Match",
        ForecastModel.Ecmwf => "ECMWF IFS",
        ForecastModel.Gfs => "NOAA GFS",
        ForecastModel.Icon => "DWD ICON",
        ForecastModel.Gem => "Environment Canada GEM",
        ForecastModel.MeteoFrance => "Météo-France",
        ForecastModel.Ukmo => "UK Met Office",
        _ => "JMA",
    };
}
