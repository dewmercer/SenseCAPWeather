// macos/SenseCAP_Weather/Models/LocationProvider.swift
//
// Purpose:
//   LocationProvider, a one-shot device-location fetch (with permission prompt)
//   for the local forecast.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import CoreLocation
import Foundation

/// One-shot device location, used only by LocalForecastView (the phone/Mac's
/// own live position, unlike ForecastView's station-registered one — see
/// ios/README.md's "Local forecast"). Not a continuous location stream: a
/// forecast doesn't need live tracking, just "where are we right now" on
/// each refresh, so this requests a single fix per call rather than
/// subscribing to updates.
@MainActor
@Observable
final class LocationProvider: NSObject, CLLocationManagerDelegate {
    /// Failure modes `currentCoordinate()` can throw.
    enum LocationError: LocalizedError {
        /// The user has denied (or not granted) location permission.
        case denied
        /// A location fix could not be obtained for some other reason.
        case unavailable

        /// The user-facing message for this error, in the user's language.
        var errorDescription: String? {
            switch self {
            case .denied:
                return String(localized: "Location access is denied. Enable it for this app in Settings to see the local forecast.")
            case .unavailable:
                return String(localized: "Could not determine the current location.")
            }
        }
    }

    /// The underlying Core Location manager driving authorization requests
    /// and one-shot location fixes.
    private let manager: CLLocationManager
    /// The `currentCoordinate()` calls waiting for the location fix now being
    /// obtained; empty when none is. The `CLLocationManagerDelegate`
    /// callbacks below resume them all.
    private var continuations: [CheckedContinuation<CLLocationCoordinate2D, Error>] = []

    /// The manager's current authorization status, mirrored here so SwiftUI
    /// views can observe it without holding a reference to `manager` itself.
    private(set) var authorizationStatus: CLAuthorizationStatus

    /// Creates the provider: records the current authorization status, becomes the
    /// location manager's delegate and asks for kilometre accuracy.
    ///
    /// - Parameter manager: The location manager to use; tests pass a stand-in.
    init(manager: CLLocationManager = CLLocationManager()) {
        self.manager = manager
        authorizationStatus = manager.authorizationStatus
        super.init()
        manager.delegate = self
        manager.desiredAccuracy = kCLLocationAccuracyKilometer
    }

    /// Requests (prompting for permission first if needed) a single current
    /// location fix. Calls made while a fix is being obtained share it.
    ///
    /// - Returns: The device's current coordinate.
    /// - Throws: `LocationError.denied` if permission is denied,
    ///   `CancellationError` if the task is cancelled while the permission
    ///   prompt is up, `LocationError.unavailable`/the underlying Core
    ///   Location error if a fix couldn't be obtained.
    func currentCoordinate() async throws -> CLLocationCoordinate2D {
        if authorizationStatus == .notDetermined {
            manager.requestWhenInUseAuthorization()
            while authorizationStatus == .notDetermined { // until the system prompt is answered
                try await Task.sleep(nanoseconds: 100_000_000)
            }
        }
        guard isAuthorized else {
            throw LocationError.denied
        }

        return try await withCheckedThrowingContinuation { continuation in
            continuations.append(continuation)
            if continuations.count == 1 { manager.requestLocation() }
        }
    }

    // CLAuthorizationStatus.authorizedWhenInUse doesn't exist on macOS —
    // there's no foreground/background distinction there the way there is
    // on iOS, so a granted request always lands on .authorizedAlways.
    /// Whether `authorizationStatus` currently permits requesting a location.
    private var isAuthorized: Bool {
        #if os(macOS)
        return authorizationStatus == .authorizedAlways
        #else
        return authorizationStatus == .authorizedWhenInUse || authorizationStatus == .authorizedAlways
        #endif
    }

    /// `CLLocationManagerDelegate` callback: mirrors the manager's updated
    /// authorization status onto `authorizationStatus`, hopping back to the
    /// main actor since this delegate method may be called off it.
    ///
    /// - Parameter manager: The location manager reporting the change.
    nonisolated func locationManagerDidChangeAuthorization(_ manager: CLLocationManager) {
        let status = manager.authorizationStatus
        Task { @MainActor in
            self.authorizationStatus = status
        }
    }

    /// Ends every waiting `currentCoordinate()` call.
    ///
    /// - Parameter result: What they return or throw.
    private func finish(_ result: Result<CLLocationCoordinate2D, Error>) {
        let waiting = continuations
        continuations = []
        for continuation in waiting { continuation.resume(with: result) }
    }

    /// `CLLocationManagerDelegate` callback: ends the waiting
    /// `currentCoordinate()` calls with the newest reported location.
    ///
    /// - Parameters:
    ///   - manager: The location manager reporting the update.
    ///   - locations: The locations received; only the most recent is used.
    nonisolated func locationManager(_ manager: CLLocationManager, didUpdateLocations locations: [CLLocation]) {
        guard let coordinate = locations.last?.coordinate else { return }
        Task { @MainActor in
            self.finish(.success(coordinate))
        }
    }

    /// `CLLocationManagerDelegate` callback: ends the waiting
    /// `currentCoordinate()` calls with the reported failure.
    ///
    /// - Parameters:
    ///   - manager: The location manager reporting the failure.
    ///   - error: The underlying Core Location error.
    nonisolated func locationManager(_ manager: CLLocationManager, didFailWithError error: Error) {
        Task { @MainActor in
            self.finish(.failure(error))
        }
    }
}
