// windows/SenseCAP_Weather/Networking/OpenMeteoForecastClient.cs
//
// Purpose:
//   Client for Open-Meteo's global forecast API, used as the NWS fallback and for
//   chosen weather models, and the exception it throws.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

using System.Net.Http;
using System.Globalization;
using System.Text.Json;
using SenseCAP_Weather.Models;
using SenseCAP_Weather.Support;

namespace SenseCAP_Weather.Networking;

/// <summary>Which failure mode an <see cref="OpenMeteoForecastException"/> represents.</summary>
public enum OpenMeteoForecastErrorKind
{
    /// <summary>Open-Meteo answered with an unsuccessful HTTP status.</summary>
    Http,
    /// <summary>The request could not be completed.</summary>
    Network,
    /// <summary>The response lacked the expected fields.</summary>
    MalformedResponse,
}

/// <summary>Thrown by <see cref="OpenMeteoForecastClient"/>'s methods on any request/response failure.</summary>
public sealed class OpenMeteoForecastException : Exception
{
    /// <summary>Which failure mode this is.</summary>
    public OpenMeteoForecastErrorKind Kind { get; }
    /// <summary>HTTP status code for <see cref="OpenMeteoForecastErrorKind.Http"/>; otherwise null.</summary>
    public int? HttpStatusCode { get; }

    /// <summary>Creates the exception; use the static factories.</summary>
    /// <param name="kind">Failure mode.</param>
    /// <param name="message">Localized message.</param>
    /// <param name="httpStatusCode">HTTP status, or null.</param>
    /// <param name="inner">Underlying exception, or null.</param>
    private OpenMeteoForecastException(OpenMeteoForecastErrorKind kind, string message, int? httpStatusCode = null, Exception? inner = null)
        : base(message, inner)
    {
        Kind = kind;
        HttpStatusCode = httpStatusCode;
    }

    /// <summary>Builds the error for an unsuccessful status.</summary>
    /// <param name="statusCode">The HTTP status code.</param>
    /// <returns>The exception.</returns>
    public static OpenMeteoForecastException Http(int statusCode) =>
        new(OpenMeteoForecastErrorKind.Http, Loc.F("Open-Meteo returned HTTP {0}.", statusCode), statusCode);

    /// <summary>Builds the error for a transport failure.</summary>
    /// <param name="inner">The underlying exception.</param>
    /// <returns>The exception.</returns>
    public static OpenMeteoForecastException Network(Exception inner) =>
        new(OpenMeteoForecastErrorKind.Network, Loc.F("Could not reach Open-Meteo: {0}", inner.Message), inner: inner);

    /// <summary>Builds the error for an unexpected response.</summary>
    /// <returns>The exception.</returns>
    public static OpenMeteoForecastException MalformedResponse() =>
        new(OpenMeteoForecastErrorKind.MalformedResponse, Loc.T("Open-Meteo returned an unexpected response shape."));
}

/// <summary>
/// Global forecast fallback for <see cref="NWSClient"/>, which only covers
/// the US (see its own doc comment) — <see cref="ForecastService"/> falls
/// back to this whenever NWS can't serve a location. Open-Meteo's forecast
/// API (https://open-meteo.com/en/docs) is free, no API key, global
/// coverage — same source <see cref="AirQualityClient"/> already talks to,
/// just the weather-forecast endpoint instead of the air-quality one.
/// Builds the same <see cref="HourlyForecastPeriod"/>/<see cref="DailyForecastPeriod"/>
/// models NWSClient does (via <c>WeatherIconKeyExtensions.ForWMOCode</c> in
/// Models/Forecast.cs, translating Open-Meteo's numeric WMO weather codes
/// instead of NWS's free-text shortForecast), so ForecastView/
/// LocalForecastView and their card views don't need to know which source
/// produced them.
/// </summary>
public sealed class OpenMeteoForecastClient
{
    /// <summary>Open-Meteo forecast API base URL used by every request in this client.</summary>
    private const string Host = "https://api.open-meteo.com/v1/forecast";
    /// <summary>The HttpClient used to perform requests — real callers use the shared default; tests inject one built on a stub <see cref="HttpMessageHandler"/>.</summary>
    private readonly HttpClient _httpClient;

    /// <summary>Creates the client.</summary>
    /// <param name="httpClient">Client to perform requests on. Defaults to a shared instance.</param>
    public OpenMeteoForecastClient(HttpClient? httpClient = null)
    {
        _httpClient = httpClient ?? SharedHttpClient.Instance;
    }

    /// <summary>
    /// Fetches the next <paramref name="hours"/> hourly forecast periods for a coordinate.
    /// </summary>
    /// <param name="model">Open-Meteo model id sent as the <c>models</c> parameter (e.g. "ecmwf_ifs025"); null lets Open-Meteo choose.</param>
    /// <exception cref="OpenMeteoForecastException">On any request/response failure.</exception>
    /// <param name="latitude">Degrees north.</param>
    /// <param name="longitude">Degrees east.</param>
    /// <param name="hours">Maximum number of periods; 24 by default.</param>
    /// <param name="cancellationToken">Cancels the request.</param>
    /// <returns>Up to <paramref name="hours"/> periods in the order Open-Meteo lists them, in °F and mph.</returns>
    /// <exception cref="OperationCanceledException">If the request was cancelled.</exception>
    /// <exception cref="JsonException">If a successful response's body is not JSON.</exception>
    /// <exception cref="FormatException">If a temperature, code, probability or day flag is not an integer.</exception>
    public async Task<IReadOnlyList<HourlyForecastPeriod>> FetchHourlyAsync(
        double latitude, double longitude, int hours = 24, CancellationToken cancellationToken = default, string? model = null)
    {
        using var document = await FetchAsync(new Dictionary<string, string>
        {
            ["latitude"] = latitude.ToString(CultureInfo.InvariantCulture),
            ["longitude"] = longitude.ToString(CultureInfo.InvariantCulture),
            ["hourly"] = "temperature_2m,precipitation_probability,weather_code,is_day,wind_speed_10m,wind_gusts_10m,wind_direction_10m",
            ["temperature_unit"] = "fahrenheit",
            ["wind_speed_unit"] = "mph",
            ["forecast_days"] = "7",
            ["timezone"] = "UTC",
        }, cancellationToken, model).ConfigureAwait(false);

        var root = document.RootElement;
        if (!root.TryGetProperty("hourly", out var hourly) || hourly.ValueKind != JsonValueKind.Object
            || !TryGetArray(hourly, "time", out var times)
            || !TryGetArray(hourly, "temperature_2m", out var temperatures)
            || !TryGetArray(hourly, "weather_code", out var codes)
            || !TryGetArray(hourly, "is_day", out var isDayFlags))
        {
            throw OpenMeteoForecastException.MalformedResponse();
        }
        TryGetArray(hourly, "precipitation_probability", out var pops);
        TryGetArray(hourly, "wind_speed_10m", out var windSpeeds);
        TryGetArray(hourly, "wind_gusts_10m", out var windGusts);
        TryGetArray(hourly, "wind_direction_10m", out var windDirections);

        var result = new List<HourlyForecastPeriod>();
        for (var index = 0; index < times.Count && result.Count < hours; index++)
        {
            if (!TryParseNaiveTime(GetString(times, index), out var time))
            {
                continue;
            }
            var rawCode = GetInt(codes, index);
            // A model with a short horizon (e.g. Météo-France) returns all-null entries past it: skip them rather than show a blank "Clear sky".
            if (rawCode == null && GetInt(temperatures, index) == null)
            {
                continue;
            }
            var code = rawCode ?? 0;
            var isDaytime = (GetInt(isDayFlags, index) ?? 1) == 1;
            var windSpeed = GetDouble(windSpeeds, index);
            var windGust = GetDouble(windGusts, index);

            result.Add(new HourlyForecastPeriod(
                time,
                GetInt(temperatures, index),
                "F",
                WeatherIconKeyExtensions.ForWMOCode(code, isDaytime),
                ShortForecast(code),
                GetInt(pops, index),
                WindText(windSpeed),
                GetDouble(windDirections, index) is { } direction ? MeasurementInfo.CompassLabel(direction) : null,
                GustText(windGust, windSpeed)));
        }
        return result;
    }

    /// <summary>
    /// Fetches the next <paramref name="days"/> calendar days of daily (high/low) forecast for a coordinate.
    /// </summary>
    /// <param name="model">Open-Meteo model id sent as the <c>models</c> parameter; null lets Open-Meteo choose.</param>
    /// <exception cref="OpenMeteoForecastException">On any request/response failure.</exception>
    /// <param name="latitude">Degrees north.</param>
    /// <param name="longitude">Degrees east.</param>
    /// <param name="days">Maximum number of days; 7 by default.</param>
    /// <param name="cancellationToken">Cancels the request.</param>
    /// <returns>Up to <paramref name="days"/> entries in date order, in °F and mph.</returns>
    /// <exception cref="OperationCanceledException">If the request was cancelled.</exception>
    /// <exception cref="JsonException">If a successful response's body is not JSON.</exception>
    /// <exception cref="FormatException">If a high, low or code is not an integer.</exception>
    public async Task<IReadOnlyList<DailyForecastPeriod>> FetchDailyAsync(
        double latitude, double longitude, int days = 7, CancellationToken cancellationToken = default, string? model = null)
    {
        using var document = await FetchAsync(new Dictionary<string, string>
        {
            ["latitude"] = latitude.ToString(CultureInfo.InvariantCulture),
            ["longitude"] = longitude.ToString(CultureInfo.InvariantCulture),
            ["daily"] = "weather_code,temperature_2m_max,temperature_2m_min,wind_speed_10m_max,wind_gusts_10m_max,wind_direction_10m_dominant",
            ["temperature_unit"] = "fahrenheit",
            ["wind_speed_unit"] = "mph",
            ["forecast_days"] = "7",
            ["timezone"] = "UTC",
        }, cancellationToken, model).ConfigureAwait(false);

        var root = document.RootElement;
        if (!root.TryGetProperty("daily", out var daily) || daily.ValueKind != JsonValueKind.Object
            || !TryGetArray(daily, "time", out var times)
            || !TryGetArray(daily, "temperature_2m_max", out var highs)
            || !TryGetArray(daily, "temperature_2m_min", out var lows)
            || !TryGetArray(daily, "weather_code", out var codes))
        {
            throw OpenMeteoForecastException.MalformedResponse();
        }
        TryGetArray(daily, "wind_speed_10m_max", out var windSpeeds);
        TryGetArray(daily, "wind_gusts_10m_max", out var windGusts);
        TryGetArray(daily, "wind_direction_10m_dominant", out var windDirections);

        var result = new List<DailyForecastPeriod>();
        for (var index = 0; index < times.Count && result.Count < days; index++)
        {
            // Daily "time" values are bare dates ("2026-08-18"), not
            // date-times — anchored to noon UTC so they land safely inside
            // the right calendar day regardless of the machine's own
            // timezone offset.
            if (!TryParseNaiveDate(GetString(times, index), out var date))
            {
                continue;
            }
            var rawCode = GetInt(codes, index);
            // Same as hourly: an entry with no code and no temperatures at all is past the model's horizon.
            if (rawCode == null && GetInt(highs, index) == null && GetInt(lows, index) == null)
            {
                continue;
            }
            var code = rawCode ?? 0;
            var windSpeed = GetDouble(windSpeeds, index);
            var windGust = GetDouble(windGusts, index);

            result.Add(new DailyForecastPeriod(
                date,
                GetInt(highs, index),
                GetInt(lows, index),
                "F",
                WeatherIconKeyExtensions.ForWMOCode(code, true),
                ShortForecast(code),
                WindText(windSpeed),
                GetDouble(windDirections, index) is { } direction ? MeasurementInfo.CompassLabel(direction) : null,
                GustText(windGust, windSpeed)));
        }
        return result;
    }

    /// <summary>
    /// Open-Meteo returns naive "YYYY-MM-DDTHH:mm" wall-clock strings in the
    /// requested timezone (we always request UTC) — no seconds, no offset —
    /// so append both before parsing. Same approach as AirQualityClient's
    /// own naive-time parsing.
    /// </summary>
    /// <param name="text">The naive time string, or null.</param>
    /// <param name="result">Receives the UTC time; default on failure.</param>
    /// <returns>True if parsed.</returns>
    private static bool TryParseNaiveTime(string? text, out DateTimeOffset result)
    {
        result = default;
        return text != null && DateTimeOffset.TryParse(
            text + ":00Z", CultureInfo.InvariantCulture, DateTimeStyles.AssumeUniversal | DateTimeStyles.AdjustToUniversal, out result);
    }

    /// <summary>Daily values are bare "YYYY-MM-DD" dates, one level coarser than the hourly timestamps above — anchor to noon UTC rather than midnight so the resulting date can't drift into the adjacent calendar day once interpreted in the machine's own timezone.</summary>
    /// <param name="text">The date string, or null.</param>
    /// <param name="result">Receives noon UTC of that date; default on failure.</param>
    /// <returns>True if parsed.</returns>
    private static bool TryParseNaiveDate(string? text, out DateTimeOffset result)
    {
        result = default;
        return text != null && DateTimeOffset.TryParse(
            text + "T12:00:00Z", CultureInfo.InvariantCulture, DateTimeStyles.AssumeUniversal | DateTimeStyles.AdjustToUniversal, out result);
    }

    /// <summary>Open-Meteo has no free-text equivalent of NWS's shortForecast — just numeric WMO weather codes — so this is the closest match to what a card's caption line shows on the NWS-backed path.</summary>
    /// <param name="code">The WMO weather interpretation code reported by Open-Meteo.</param>
    /// <returns>A short human-readable condition summary.</returns>
    private static string ShortForecast(int code) => code switch
    {
        0 => Loc.T("Clear"),
        1 => Loc.T("Mainly Clear"),
        2 => Loc.T("Partly Cloudy"),
        3 => Loc.T("Overcast"),
        45 or 48 => Loc.T("Fog"),
        51 or 53 or 55 => Loc.T("Drizzle"),
        56 or 57 => Loc.T("Freezing Drizzle"),
        61 or 63 or 65 => Loc.T("Rain"),
        66 or 67 => Loc.T("Freezing Rain"),
        71 or 73 or 75 => Loc.T("Snow"),
        77 => Loc.T("Snow Grains"),
        80 or 81 or 82 => Loc.T("Rain Showers"),
        85 or 86 => Loc.T("Snow Showers"),
        95 => Loc.T("Thunderstorm"),
        96 or 99 => Loc.T("Thunderstorm, Hail"),
        _ => Loc.T("Mixed"),
    };

    /// <summary>Formats a wind speed (already fetched in mph, via <c>wind_speed_unit=mph</c>) as free text matching NWSClient's own format (e.g. "10 mph"), so ForecastCards' rendering doesn't need to know which source produced a period.</summary>
    /// <param name="mph">Wind speed in miles per hour, or null if not reported.</param>
    /// <returns>"&lt;rounded&gt; mph", or null if <paramref name="mph"/> is null.</returns>
    private static string? WindText(double? mph) => mph is { } value
        ? $"{(int)Math.Round(value, MidpointRounding.AwayFromZero)} mph"
        : null;

    /// <summary>
    /// Formats a wind gust as free text, but only when it's notably higher
    /// than the sustained speed — Open-Meteo always reports a gust value,
    /// even a calm one equal to the sustained speed, unlike NWS's own
    /// windGust field (which is only present for a genuinely gusty period).
    /// A 10 mph margin approximates that same "notably gustier" threshold.
    /// </summary>
    /// <param name="mph">Gust speed in miles per hour, or null if not reported.</param>
    /// <param name="sustained">This period's sustained wind speed in miles per hour, for comparison.</param>
    /// <returns>"&lt;rounded&gt; mph", or null if either value is null or the gust isn't at least 10 mph above the sustained speed.</returns>
    private static string? GustText(double? mph, double? sustained) =>
        mph is { } gust && sustained is { } baseline && gust >= baseline + 10
            ? $"{(int)Math.Round(gust, MidpointRounding.AwayFromZero)} mph"
            : null;

    /// <summary>
    /// Builds and sends a GET request against the Open-Meteo forecast API.
    /// </summary>
    /// <param name="query">The base query parameters.</param>
    /// <param name="cancellationToken">Cancels the request.</param>
    /// <param name="model">Open-Meteo model id added as the <c>models</c> parameter; null adds none.</param>
    /// <exception cref="OperationCanceledException">If the request was cancelled.</exception>
    /// <exception cref="OpenMeteoForecastException"><see cref="OpenMeteoForecastErrorKind.Network"/> for any other transport failure, <see cref="OpenMeteoForecastErrorKind.Http"/> for a non-200 status.</exception>
    /// <returns>The parsed body; the caller disposes it.</returns>
    /// <exception cref="JsonException">If a successful response's body is not JSON.</exception>
    private async Task<JsonDocument> FetchAsync(IReadOnlyDictionary<string, string> query, CancellationToken cancellationToken, string? model = null)
    {
        // A given model id is sent as Open-Meteo's `models` parameter; null lets Open-Meteo choose.
        var effective = model == null ? query : new Dictionary<string, string>(query) { ["models"] = model };
        var queryString = string.Join("&", effective.Select(kv => $"{Uri.EscapeDataString(kv.Key)}={Uri.EscapeDataString(kv.Value)}"));
        using var request = new HttpRequestMessage(HttpMethod.Get, $"{Host}?{queryString}");
        request.Headers.Accept.Add(new System.Net.Http.Headers.MediaTypeWithQualityHeaderValue("application/json"));

        HttpResponseMessage response;
        try
        {
            response = await _httpClient.SendAsync(request, cancellationToken).ConfigureAwait(false);
        }
        catch (OperationCanceledException) when (cancellationToken.IsCancellationRequested)
        {
            throw;
        }
        catch (Exception ex)
        {
            throw OpenMeteoForecastException.Network(ex);
        }

        using var _ = response;
        if (!response.IsSuccessStatusCode)
        {
            throw OpenMeteoForecastException.Http((int)response.StatusCode);
        }
        var data = await response.Content.ReadAsByteArrayAsync(cancellationToken).ConfigureAwait(false);
        return JsonDocument.Parse(data);
    }

    /// <summary>Defensive against Open-Meteo's parallel-array response ever coming back with mismatched lengths between fields — same spirit as the null-checking every field lookup here already does.</summary>
    /// <param name="parent">A JSON object.</param>
    /// <param name="property">Property name.</param>
    /// <param name="array">Receives the elements; empty on failure.</param>
    /// <returns>True if the property is an array.</returns>
    private static bool TryGetArray(JsonElement parent, string property, out List<JsonElement> array)
    {
        if (parent.TryGetProperty(property, out var value) && value.ValueKind == JsonValueKind.Array)
        {
            array = [.. value.EnumerateArray()];
            return true;
        }
        array = [];
        return false;
    }

    /// <summary>Reads a string from an array.</summary>
    /// <param name="array">The elements.</param>
    /// <param name="index">Zero or more.</param>
    /// <returns>The string, or null if past the end or not a string.</returns>
    private static string? GetString(List<JsonElement> array, int index) =>
        index < array.Count && array[index].ValueKind == JsonValueKind.String ? array[index].GetString() : null;

    /// <summary>Reads an integer from an array.</summary>
    /// <param name="array">The elements.</param>
    /// <param name="index">Zero or more.</param>
    /// <returns>The number, or null if past the end or not a number.</returns>
    /// <exception cref="FormatException">When the number is not a 32-bit integer.</exception>
    private static int? GetInt(List<JsonElement> array, int index) =>
        index < array.Count && array[index].ValueKind == JsonValueKind.Number ? array[index].GetInt32() : null;

    /// <summary>Reads a double from an array.</summary>
    /// <param name="array">The elements.</param>
    /// <param name="index">Zero or more.</param>
    /// <returns>The number, or null if past the end or not a number.</returns>
    private static double? GetDouble(List<JsonElement> array, int index) =>
        index < array.Count && array[index].ValueKind == JsonValueKind.Number ? array[index].GetDouble() : null;
}
