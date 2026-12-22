// windows/SenseCAP_WeatherTests/Networking/ForecastServiceTests.cs
//
// Purpose:
//   Tests for forecast source selection and fallback.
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
/// Tests for ForecastService (Networking/ForecastService.cs): the
/// NWS-first, Open-Meteo-fallback behavior for both FetchHourlyAsync and
/// FetchDailyAsync.
/// </summary>
[TestClass]
public sealed class ForecastServiceTests
{
    /// <summary>Stub handler behind the client under test.</summary>
    private MockHttpMessageHandler _handler = null!;
    /// <summary>The service under test.</summary>
    private ForecastService _service = null!;

    /// <summary>Creates a service on a mocked HttpClient for each test.</summary>
    [TestInitialize]
    public void Setup()
    {
        HttpClient httpClient;
        (httpClient, _handler) = MockHttpMessageHandler.CreateClient();
        _service = new ForecastService(httpClient);
    }

    /// <summary>Builds a JSON response.</summary>
    /// <param name="status">HTTP status code.</param>
    /// <param name="body">Response body.</param>
    /// <returns>The response.</returns>
    private static HttpResponseMessage JsonResponse(int status, string body) => new((HttpStatusCode)status)
    {
        Content = new StringContent(body, Encoding.UTF8, "application/json"),
    };

    /// <summary>A minimal one-hour Open-Meteo response.</summary>
    private const string OpenMeteoHourlyBody = """
    {"hourly": {"time": ["2024-01-01T00:00"], "temperature_2m": [50], "weather_code": [0], "is_day": [1]}}
    """;

    /// <summary>When NWS's /points returns no coverage for a location, the request must fall through to Open-Meteo and still return data.</summary>
    /// <returns>A task that completes when the test finishes.</returns>
    [TestMethod]
    public async Task FallsBackToOpenMeteoWhenNWSHasNoCoverage()
    {
        _handler.Handler = request => request.RequestUri!.Host.Contains("weather.gov")
            ? JsonResponse(200, "{}") // no forecast URLs -> NWSException.NoForecastForLocation
            : JsonResponse(200, OpenMeteoHourlyBody);

        var periods = await _service.FetchHourlyAsync(0, 0);
        Assert.AreEqual(1, periods.Count);
        Assert.AreEqual(50, periods[0].Temperature);
    }

    /// <summary>When NWS succeeds, Open-Meteo must never be consulted.</summary>
    /// <returns>A task that completes when the test finishes.</returns>
    [TestMethod]
    public async Task UsesNWSWhenItSucceeds()
    {
        var openMeteoWasCalled = false;
        _handler.Handler = request =>
        {
            if (request.RequestUri!.Host.Contains("weather.gov"))
            {
                return request.RequestUri.AbsolutePath.Contains("/points/")
                    ? JsonResponse(200, """{"properties": {"forecast": "https://api.weather.gov/f", "forecastHourly": "https://api.weather.gov/fh"}}""")
                    : JsonResponse(200, """{"properties": {"periods": [{"startTime": "2024-01-01T00:00:00-05:00", "isDaytime": true, "shortForecast": "Sunny", "temperature": 68, "temperatureUnit": "F"}]}}""");
            }
            openMeteoWasCalled = true;
            return JsonResponse(200, OpenMeteoHourlyBody);
        };

        var periods = await _service.FetchHourlyAsync(47.6, -122.3);
        Assert.AreEqual(68, periods[0].Temperature);
        Assert.IsFalse(openMeteoWasCalled);
    }

    /// <summary>A named model must go straight to Open-Meteo for a US location: zero requests may reach NWS.</summary>
    /// <returns>A task that completes when the test finishes.</returns>
    [TestMethod]
    public async Task NamedModelSkipsNws()
    {
        var urls = new List<string>();
        _handler.Handler = request =>
        {
            urls.Add(request.RequestUri!.ToString());
            return JsonResponse(200, OpenMeteoHourlyBody);
        };

        var periods = await _service.FetchHourlyAsync(47.6, -122.3, model: ForecastModel.Ecmwf);
        Assert.AreEqual(50, periods[0].Temperature);
        Assert.IsFalse(urls.Any(u => u.Contains("weather.gov")));
        Assert.IsTrue(urls.All(u => u.Contains("models=ecmwf_ifs025")));
    }

    /// <summary>If the chosen model's Open-Meteo request fails, the error surfaces; NWS must not be tried as a silent fallback.</summary>
    /// <returns>A task that completes when the test finishes.</returns>
    [TestMethod]
    public async Task NamedModelFailureDoesNotFallBackToNws()
    {
        var urls = new List<string>();
        _handler.Handler = request =>
        {
            urls.Add(request.RequestUri!.ToString());
            return JsonResponse(500, "{}");
        };

        try
        {
            await _service.FetchDailyAsync(47.6, -122.3, model: ForecastModel.Gfs);
            Assert.Fail("expected an Open-Meteo failure");
        }
        catch (OpenMeteoForecastException)
        {
            // Expected: the failure surfaces instead of falling back to NWS.
        }
        Assert.IsFalse(urls.Any(u => u.Contains("weather.gov")));
    }

    /// <summary>Automatic (the default) keeps today's NWS-first behaviour.</summary>
    /// <returns>A task that completes when the test finishes.</returns>
    [TestMethod]
    public async Task AutomaticStillTriesNwsFirst()
    {
        var urls = new List<string>();
        _handler.Handler = request =>
        {
            urls.Add(request.RequestUri!.ToString());
            return JsonResponse(503, "{}");
        };

        try { await _service.FetchHourlyAsync(47.6, -122.3, model: ForecastModel.Automatic); } catch { }
        Assert.IsTrue(urls[0].Contains("weather.gov"));
    }

    /// <summary>A cancelled token with a named model must surface as cancellation, not a generic failure.</summary>
    /// <returns>A task that completes when the test finishes.</returns>
    [TestMethod]
    public async Task NamedModelCancellationPropagates()
    {
        using var cts = new CancellationTokenSource();
        cts.Cancel();
        _handler.Handler = _ => JsonResponse(200, OpenMeteoHourlyBody);

        try
        {
            await _service.FetchHourlyAsync(1, 2, model: ForecastModel.Icon, cancellationToken: cts.Token);
            Assert.Fail("expected cancellation");
        }
        catch (OperationCanceledException)
        {
            // Expected: cancellation must not be reported as an Open-Meteo failure.
        }
    }
}
