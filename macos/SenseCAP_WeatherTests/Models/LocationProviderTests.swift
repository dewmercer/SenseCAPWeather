// macos/SenseCAP_WeatherTests/Models/LocationProviderTests.swift
//
// Purpose:
//   Unit tests for LocationProvider's permission prompt and overlapping requests.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import CoreLocation
import XCTest
@testable import SenseCAP_Weather

/// A location manager that shows no prompt and reports no location by itself:
/// each test decides what the user and the system answer.
private final class FakeLocationManager: CLLocationManager {
    /// The status reported to the app; .notDetermined until a test answers the prompt.
    var status: CLAuthorizationStatus = .notDetermined
    /// How many times a location was asked for.
    private(set) var locationRequests = 0
    /// How many times permission was asked for.
    private(set) var permissionRequests = 0

    override var authorizationStatus: CLAuthorizationStatus { status }
    override func requestWhenInUseAuthorization() { permissionRequests += 1 }
    override func requestLocation() { locationRequests += 1 }
}

/// Tests for LocationProvider (Models/LocationProvider.swift) with a stand-in
/// location manager: waiting for the permission prompt, and several requests
/// at once.
@MainActor
final class LocationProviderTests: XCTestCase {
    /// The stand-in manager behind `provider`.
    private var manager: FakeLocationManager!
    /// The provider under test.
    private var provider: LocationProvider!

    override func setUp() async throws {
        manager = FakeLocationManager()
        provider = LocationProvider(manager: manager)
    }

    /// Waits until a condition holds, failing the test after 2 seconds.
    ///
    /// - Parameter condition: What to wait for.
    private func wait(until condition: () -> Bool) async throws {
        for _ in 0..<200 where !condition() {
            try await Task.sleep(for: .milliseconds(10))
        }
        XCTAssertTrue(condition())
    }

    /// Answers the permission prompt.
    ///
    /// - Parameter status: What the user chose.
    private func answerPrompt(_ status: CLAuthorizationStatus) {
        manager.status = status
        provider.locationManagerDidChangeAuthorization(manager)
    }

    /// Someone who takes longer than 5 seconds to answer the prompt must get
    /// the forecast, not "denied".
    func testWaitsForASlowAnswerToThePrompt() async throws {
        let request = Task { try await provider.currentCoordinate() }
        try await wait { manager.permissionRequests == 1 }
        // Core Location reports the unanswered state too; it isn't an answer.
        provider.locationManagerDidChangeAuthorization(manager)
        try await Task.sleep(for: .seconds(6))
        answerPrompt(.authorizedAlways)
        try await wait { manager.locationRequests == 1 }
        provider.locationManager(manager, didUpdateLocations: [CLLocation(latitude: 49, longitude: -72)])
        let coordinate = try await request.value
        XCTAssertEqual(coordinate.latitude, 49)
    }

    /// Choosing "Don't Allow" must be reported as denied.
    func testRefusingThePromptIsDenied() async throws {
        let request = Task { try await provider.currentCoordinate() }
        try await wait { manager.permissionRequests == 1 }
        answerPrompt(.denied)
        do {
            _ = try await request.value
            XCTFail("expected LocationError.denied")
        } catch LocationProvider.LocationError.denied {
        }
        XCTAssertEqual(manager.locationRequests, 0)
    }

    /// Two requests at once must both get the location; before, the first
    /// never finished.
    func testOverlappingRequestsBothFinish() async throws {
        answerPrompt(.authorizedAlways)
        try await wait { provider.authorizationStatus == .authorizedAlways }
        let finished = expectation(description: "both requests finish")
        finished.expectedFulfillmentCount = 2
        for _ in 0..<2 {
            Task {
                let coordinate = try await provider.currentCoordinate()
                XCTAssertEqual(coordinate.longitude, -72)
                finished.fulfill()
            }
        }
        try await Task.sleep(for: .milliseconds(100))
        provider.locationManager(manager, didUpdateLocations: [CLLocation(latitude: 49, longitude: -72)])
        await fulfillment(of: [finished], timeout: 2)
    }

    /// A failure must reach every waiting request, and the next one must ask again.
    func testFailureReachesEveryRequestAndTheNextOneAsksAgain() async throws {
        answerPrompt(.authorizedAlways)
        try await wait { provider.authorizationStatus == .authorizedAlways }
        let failed = expectation(description: "both requests fail")
        failed.expectedFulfillmentCount = 2
        for _ in 0..<2 {
            Task {
                do {
                    _ = try await provider.currentCoordinate()
                } catch is CLError {
                    failed.fulfill()
                }
            }
        }
        try await wait { manager.locationRequests > 0 }
        try await Task.sleep(for: .milliseconds(100))
        provider.locationManager(manager, didFailWithError: CLError(.locationUnknown))
        await fulfillment(of: [failed], timeout: 2)
        let asked = manager.locationRequests
        let next = Task { try await provider.currentCoordinate() }
        try await wait { manager.locationRequests == asked + 1 }
        provider.locationManager(manager, didUpdateLocations: [CLLocation(latitude: 1, longitude: 2)])
        _ = try await next.value
    }
}
