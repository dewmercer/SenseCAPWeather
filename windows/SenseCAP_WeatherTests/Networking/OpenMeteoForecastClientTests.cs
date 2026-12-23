// windows/SenseCAP_WeatherTests/Networking/OpenMeteoForecastClientTests.cs
//
// Purpose:
//   Tests for the Open-Meteo forecast client with a mocked HttpClient.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

using System.Net.Http;
using System.Net;
using System.Text;
using Microsoft.VisualStudio.TestTools.UnitTesting;
using SenseCAP_Weather.Models;
using SenseCAP_Weather.Networking;
using SenseCAP_WeatherTests.Support;

namespace SenseCAP_WeatherTests.Networking;

/// <summary>
/// Tests for OpenMeteoForecastClient (Networking/OpenMeteoForecastClient.cs),
/// against a mocked HttpClient: hourly/daily parallel-array parsing, WMO
/// weather-code -> icon/shortForecast translation, and gust-vs-sustained
/// wind-text formatting.
/// </summary>
[TestClass]
public sealed class OpenMeteoForecastClientTests
{
    /// <summary>Stub handler behind the client under test.</summary>
    private MockHttpMessageHandler _handler = null!;
    /// <summary>The client under test.</summary>
    private OpenMeteoForecastClient _client = null!;

    /// <summary>Creates a client on a mocked HttpClient for each test.</summary>
    [TestInitialize]
    public void Setup()
    {
        HttpClient httpClient;
        (httpClient, _handler) = MockHttpMessageHandler.CreateClient();
        _client = new OpenMeteoForecastClient(httpClient);
    }

    /// <summary>Builds a JSON response.</summary>
    /// <param name="body">Response body.</param>
    /// <returns>The response, status 200.</returns>
    private static HttpResponseMessage JsonResponse(string body) => new(HttpStatusCode.OK)
    {
        Content = new StringContent(body, Encoding.UTF8, "application/json"),
    };

    /// <summary>Hourly parallel arrays must zip into HourlyForecastPeriods, with the WMO code translated to an icon/shortForecast.</summary>
    /// <returns>A task that completes when the test finishes.</returns>
    [TestMethod]
    public async Task FetchHourlyParsesParallelArrays()
    {
        // Canned hourly response with a thunderstorm and strong gusts.
        const string body = """
        {"hourly": {
            "time": ["2024-01-01T00:00"],
            "temperature_2m": [68],
            "weather_code": [95],
            "is_day": [1],
            "precipitation_probability": [40],
            "wind_speed_10m": [10],
            "wind_gusts_10m": [25],
            "wind_direction_10m": [270]
        }}
        """;
        _handler.Handler = _ => JsonResponse(body);

        var periods = await _client.FetchHourlyAsync(47.6, -122.3);
        Assert.AreEqual(1, periods.Count);
        Assert.AreEqual(68, periods[0].Temperature);
        Assert.AreEqual(WeatherIconKey.Storm, periods[0].IconKey);
        Assert.AreEqual("Thunderstorm", periods[0].ShortForecast);
        Assert.AreEqual(40, periods[0].Pop);
        Assert.AreEqual("W", periods[0].WindDirection);
        Assert.AreEqual("10 mph", periods[0].WindSpeed);
        Assert.AreEqual("25 mph", periods[0].WindGust); // 25 - 10 = 15 >= 10 margin
    }

    /// <summary>A gust within 10 mph of the sustained speed must be omitted (Open-Meteo always reports a gust value, even a calm one).</summary>
    /// <returns>A task that completes when the test finishes.</returns>
    [TestMethod]
    public async Task GustCloseToSustainedIsOmitted()
    {
        // Canned hourly response whose gust is close to the sustained wind.
        const string body = """
        {"hourly": {
            "time": ["2024-01-01T00:00"], "temperature_2m": [68], "weather_code": [0], "is_day": [1],
            "wind_speed_10m": [10], "wind_gusts_10m": [12]
        }}
        """;
        _handler.Handler = _ => JsonResponse(body);

        var periods = await _client.FetchHourlyAsync(47.6, -122.3);
        Assert.IsNull(periods[0].WindGust);
    }

    /// <summary>Daily parallel arrays must zip into DailyForecastPeriods with high/low from the max/min arrays.</summary>
    /// <returns>A task that completes when the test finishes.</returns>
    [TestMethod]
    public async Task FetchDailyParsesParallelArrays()
    {
        // Canned one-day daily response.
        const string body = """
        {"daily": {
            "time": ["2024-01-01"],
            "temperature_2m_max": [75],
            "temperature_2m_min": [55],
            "weather_code": [0]
        }}
        """;
        _handler.Handler = _ => JsonResponse(body);

        var days = await _client.FetchDailyAsync(47.6, -122.3);
        Assert.AreEqual(1, days.Count);
        Assert.AreEqual(75, days[0].High);
        Assert.AreEqual(55, days[0].Low);
        Assert.AreEqual(WeatherIconKey.Sun, days[0].IconKey);
    }

    /// <summary>Decimal hourly numbers, which Open-Meteo sends for temperatures, must parse; whole-number fields drop the fraction toward zero, as the iOS, macOS and Android apps do.</summary>
    /// <returns>A task that completes when the test finishes.</returns>
    [TestMethod]
    public async Task FetchHourlyAcceptsDecimalNumbers()
    {
        // Canned response with every number written as a decimal, one temperature above zero and one below.
        const string body = """
        {"hourly": {
            "time": ["2024-01-01T00:00", "2024-01-01T01:00"],
            "temperature_2m": [68.7, -3.7],
            "weather_code": [95.0, 3.0],
            "is_day": [1.0, 0.0],
            "precipitation_probability": [40.6, 0.0],
            "wind_speed_10m": [10.4, 5.5],
            "wind_gusts_10m": [25.5, 6.1],
            "wind_direction_10m": [270.0, 90.0]
        }}
        """;
        _handler.Handler = _ => JsonResponse(body);

        var periods = await _client.FetchHourlyAsync(47.6, -122.3);
        Assert.AreEqual(2, periods.Count);
        Assert.AreEqual(68, periods[0].Temperature);
        Assert.AreEqual(-3, periods[1].Temperature);
        Assert.AreEqual(WeatherIconKey.Storm, periods[0].IconKey);
        Assert.AreEqual(WeatherIconKeyExtensions.ForWMOCode(3, false), periods[1].IconKey);
        Assert.AreEqual(40, periods[0].Pop);
        Assert.AreEqual("10 mph", periods[0].WindSpeed);
        Assert.AreEqual("26 mph", periods[0].WindGust);
        Assert.AreEqual("W", periods[0].WindDirection);
    }

    /// <summary>Decimal daily highs, lows and codes must parse, dropping the fraction toward zero.</summary>
    /// <returns>A task that completes when the test finishes.</returns>
    [TestMethod]
    public async Task FetchDailyAcceptsDecimalNumbers()
    {
        // Canned one-day response with every number written as a decimal.
        const string body = """
        {"daily": {
            "time": ["2024-01-01"],
            "temperature_2m_max": [75.9],
            "temperature_2m_min": [-5.9],
            "weather_code": [95.0]
        }}
        """;
        _handler.Handler = _ => JsonResponse(body);

        var days = await _client.FetchDailyAsync(47.6, -122.3);
        Assert.AreEqual(1, days.Count);
        Assert.AreEqual(75, days[0].High);
        Assert.AreEqual(-5, days[0].Low);
        Assert.AreEqual(WeatherIconKey.Storm, days[0].IconKey);
    }

    /// <summary>A given model id must be sent as the <c>models</c> query parameter.</summary>
    /// <returns>A task that completes when the test finishes.</returns>
    [TestMethod]
    public async Task ModelParameterAddedWhenGiven()
    {
        var urls = new List<string>();
        _handler.Handler = request =>
        {
            urls.Add(request.RequestUri!.ToString());
            return JsonResponse("""{"hourly": {"time": ["2024-01-01T00:00"], "temperature_2m": [55], "weather_code": [3], "is_day": [1]}}""");
        };
        await _client.FetchHourlyAsync(1, 2, 1, model: "ecmwf_ifs025");
        Assert.AreEqual(1, urls.Count);
        StringAssert.Contains(urls[0], "models=ecmwf_ifs025");
    }

    /// <summary>With no model given, no <c>models</c> parameter may be sent.</summary>
    /// <returns>A task that completes when the test finishes.</returns>
    [TestMethod]
    public async Task NoModelParameterByDefault()
    {
        var urls = new List<string>();
        _handler.Handler = request =>
        {
            urls.Add(request.RequestUri!.ToString());
            return JsonResponse("""{"daily": {"time": ["2024-01-01"], "temperature_2m_max": [80], "temperature_2m_min": [60], "weather_code": [0]}}""");
        };
        await _client.FetchDailyAsync(1, 2, 1);
        Assert.IsFalse(urls[0].Contains("models="));
    }

    /// <summary>Models with a short horizon (e.g. Météo-France) return all-null entries past it; those must be dropped, not rendered as sunny days with no temperatures.</summary>
    /// <returns>A task that completes when the test finishes.</returns>
    [TestMethod]
    public async Task PeriodsWithNoDataAreDropped()
    {
        _handler.Handler = _ => JsonResponse("""{"hourly": {"time": ["2024-01-01T00:00", "2024-01-01T01:00"], "temperature_2m": [55, null], "weather_code": [3, null], "is_day": [1, null]}}""");
        var hours = await _client.FetchHourlyAsync(0, 0, 2);
        Assert.AreEqual(1, hours.Count);

        _handler.Handler = _ => JsonResponse("""{"daily": {"time": ["2024-01-01", "2024-01-02"], "temperature_2m_max": [80, null], "temperature_2m_min": [60, null], "weather_code": [0, null]}}""");
        var days = await _client.FetchDailyAsync(0, 0, 2);
        Assert.AreEqual(1, days.Count);
    }
}
