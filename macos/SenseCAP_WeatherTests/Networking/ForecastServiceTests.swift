// macos/SenseCAP_WeatherTests/Networking/ForecastServiceTests.swift
//
// Purpose:
//   Unit tests for ForecastService's NWS/Open-Meteo source selection and fallback.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import XCTest
@testable import SenseCAP_Weather

/// Tests for ForecastService (Networking/ForecastService.swift): using NWS
/// when it succeeds, and falling back to Open-Meteo (for both hourly and
/// daily) when NWS fails, against a mocked URLSession.
final class ForecastServiceTests: XCTestCase {
    /// The service under test, backed by MockURLProtocol.
    private var service: ForecastService!

    /// Creates a fresh ForecastService backed by a mocked URLSession for each test.
    override func setUp() {
        super.setUp()
        service = ForecastService(urlSession: MockURLProtocol.makeSession())
    }

    /// Clears the shared mock request handler after each test.
    override func tearDown() {
        MockURLProtocol.requestHandler = nil
        super.tearDown()
    }

    /// When NWS's /points and hourly-forecast requests both succeed, the service must return NWS's data without falling back.
    ///
    /// - Throws: If the client call fails.
    func testUsesNWSWhenItSucceeds() async throws {
        let pointsBody = """
        {"properties": {"forecast": "https://api.weather.gov/gridpoints/X/1,2/forecast",
                         "forecastHourly": "https://api.weather.gov/gridpoints/X/1,2/forecast/hourly"}}
        """.data(using: .utf8)!
        let hourlyBody = """
        {"properties": {"periods": [{"startTime": "2024-01-01T00:00:00+00:00", "temperature": 70,
                          "temperatureUnit": "F", "shortForecast": "Sunny", "isDaytime": true}]}}
        """.data(using: .utf8)!

        MockURLProtocol.requestHandler = { request in
            if request.url!.absoluteString.contains("api.weather.gov/points") {
                return (200, pointsBody, [:])
            }
            return (200, hourlyBody, [:])
        }

        let periods = try await service.fetchHourly(latitude: 47.6, longitude: -122.3, hours: 1)
        XCTAssertEqual(periods.count, 1)
        XCTAssertEqual(periods[0].temperature, 70)
    }

    /// When the NWS request fails (e.g. 503), the service must fall back to Open-Meteo's hourly forecast.
    ///
    /// - Throws: If the client call fails.
    func testFallsBackToOpenMeteoWhenNWSFails() async throws {
        let openMeteoBody = """
        {"hourly": {"time": ["2024-01-01T00:00"], "temperature_2m": [55], "weather_code": [3], "is_day": [1]}}
        """.data(using: .utf8)!

        MockURLProtocol.requestHandler = { request in
            if request.url!.absoluteString.contains("api.weather.gov") {
                return (503, Data(), [:])
            }
            return (200, openMeteoBody, [:])
        }

        let periods = try await service.fetchHourly(latitude: 47.6, longitude: -122.3, hours: 1)
        XCTAssertEqual(periods.count, 1)
        XCTAssertEqual(periods[0].temperature, 55)
        XCTAssertEqual(periods[0].unit, "F")
    }

    /// When the NWS request fails, the service must also fall back to Open-Meteo for the daily forecast.
    ///
    /// - Throws: If the client call fails.
    func testFallsBackForDailyForecastToo() async throws {
        let openMeteoBody = """
        {"daily": {"time": ["2024-01-01"], "temperature_2m_max": [80], "temperature_2m_min": [60], "weather_code": [0]}}
        """.data(using: .utf8)!

        MockURLProtocol.requestHandler = { request in
            if request.url!.absoluteString.contains("api.weather.gov") {
                return (503, Data(), [:])
            }
            return (200, openMeteoBody, [:])
        }

        let days = try await service.fetchDaily(latitude: 47.6, longitude: -122.3, days: 1)
        XCTAssertEqual(days.count, 1)
        XCTAssertEqual(days[0].high, 80)
    }

    /// A named model must go straight to Open-Meteo for a US location: zero requests may reach NWS.
    ///
    /// - Throws: If the client call fails.
    func testNamedModelSkipsNWS() async throws {
        let seen = ForecastRequestLog()
        MockURLProtocol.requestHandler = { request in
            seen.add(request.url!.absoluteString)
            return (200, #"{"hourly": {"time": ["2024-01-01T00:00"], "temperature_2m": [55], "weather_code": [3], "is_day": [1]}}"#.data(using: .utf8)!, [:])
        }
        let periods = try await service.fetchHourly(latitude: 47.6, longitude: -122.3, hours: 1, model: .ecmwf)
        XCTAssertEqual(periods.first?.temperature, 55)
        XCTAssertFalse(seen.urls.contains { $0.contains("api.weather.gov") })
        XCTAssertTrue(seen.urls.allSatisfy { $0.contains("models=ecmwf_ifs025") })
    }

    /// If the chosen model's Open-Meteo request fails, the error surfaces; NWS must not be tried as a silent fallback.
    func testNamedModelFailureDoesNotFallBackToNWS() async {
        let seen = ForecastRequestLog()
        MockURLProtocol.requestHandler = { request in
            seen.add(request.url!.absoluteString)
            return (500, Data(), [:])
        }
        do {
            _ = try await service.fetchDaily(latitude: 47.6, longitude: -122.3, days: 1, model: .gfs)
            XCTFail("expected a throw")
        } catch OpenMeteoForecastError.http(let code) {
            XCTAssertEqual(code, 500)
        } catch {
            XCTFail("expected OpenMeteoForecastError.http(500), got \(error)")
        }
        XCTAssertFalse(seen.urls.contains { $0.contains("api.weather.gov") })
    }

    /// Automatic (the default) keeps today's NWS-first behaviour.
    ///
    /// - Throws: If the client call fails.
    func testAutomaticStillTriesNWSFirst() async throws {
        let seen = ForecastRequestLog()
        MockURLProtocol.requestHandler = { request in
            seen.add(request.url!.absoluteString)
            return (503, Data(), [:])
        }
        _ = try? await service.fetchHourly(latitude: 47.6, longitude: -122.3, hours: 1, model: .automatic)
        XCTAssertTrue(seen.urls.first?.contains("api.weather.gov") ?? false)
    }

    /// A cancelled task using a named model must surface as cancellation, not a generic failure.
    func testNamedModelCancellationPropagates() async {
        MockURLProtocol.requestHandler = { _ in throw URLError(.cancelled) }
        let svc: ForecastService = service
        let task = Task { try await svc.fetchHourly(latitude: 1, longitude: 2, hours: 1, model: .icon) }
        task.cancel()
        do {
            _ = try await task.value
            XCTFail("expected cancellation")
        } catch is CancellationError {
        } catch {
            XCTAssertTrue((error as? URLError)?.code == .cancelled || error is CancellationError)
        }
    }
}

/// Thread-safe list of request URLs seen by a MockURLProtocol handler.
final class ForecastRequestLog: @unchecked Sendable {
    /// Guards `storage`.
    private let lock = NSLock()
    /// The recorded URL strings, in arrival order.
    private var storage: [String] = []

    /// Records one request URL.
    ///
    /// - Parameter url: The absolute URL string of the request.
    func add(_ url: String) { lock.lock(); storage.append(url); lock.unlock() }

    /// A snapshot of the recorded URLs.
    var urls: [String] { lock.lock(); defer { lock.unlock() }; return storage }
}
