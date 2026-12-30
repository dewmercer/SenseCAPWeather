// ios/SenseCAP_Weather/Networking/IndicatorProvisioningClient.swift
//
// Purpose:
//   IndicatorProvisioningClient, which finds SenseCAP Indicators and reTerminals over BLE and
//   sends them the SenseCAP and Wi-Fi credentials, with its errors and helpers.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import CoreBluetooth
import Foundation
import ESPProvision

/// One SenseCAP Indicator discovered over BLE while it's in provisioning
/// mode — seeed_studio/shared/weather_core/net/provisioning.c's `build_service_name()`
/// advertises it as "PROV_xxxxxx", where xxxxxx is the last 3 bytes of
/// the device's Wi-Fi station MAC address in hex (so it stays unique
/// across multiple Indicators without needing user input to tell them
/// apart). `device` is the ESPProvision SDK's handle for actually
/// connecting to and provisioning it.
struct DiscoveredIndicator: Identifiable {
    /// `Identifiable` conformance: the advertised BLE name.
    var id: String { name }
    /// The advertised BLE device name: "PROV_xxxxxx", or "PROV_E1002_xxxxxx" for a reTerminal E1002.
    let name: String
    /// The ESPProvision handle used to connect to and provision the device.
    let device: ESPDevice

    /// The name to show the user.
    var displayName: String { PairableDeviceName.display(name) }
}

/// Tells the two kinds of device that can be paired apart by the name they advertise.
enum PairableDeviceName {
    /// How a reTerminal E1002's name starts (NAME_PREFIX in
    /// seeed_studio/shared/epaper_app/setup.c). The second underscore keeps it distinct
    /// from an Indicator's "PROV_" and six digits.
    private static let reTerminalPrefix = "PROV_E1002_"
    /// How an Indicator's name starts (`s_name_prefix` in
    /// seeed_studio/shared/weather_core/net/provisioning.c), before `addressDigits` digits.
    private static let indicatorPrefix = "PROV_"
    /// How many hexadecimal digits of its address a device's name ends with.
    private static let addressDigits = 6

    /// Whether a device is a reTerminal E1002.
    /// - Parameter name: The advertised name.
    /// - Returns: False for an Indicator.
    static func isReTerminal(_ name: String) -> Bool {
        name.hasPrefix(reTerminalPrefix)
    }

    /// The name to show.
    /// - Parameter name: The advertised name.
    /// - Returns: "reTerminal E1002 (A1B2C3)" or "SenseCAP Indicator (A1B2C3)", or any other
    ///   device's name unchanged.
    static func display(_ name: String) -> String {
        if isReTerminal(name) { return "reTerminal E1002 (\(name.dropFirst(reTerminalPrefix.count)))" }
        let address = name.dropFirst(indicatorPrefix.count)
        guard name.hasPrefix(indicatorPrefix), address.count == addressDigits,
              address.allSatisfy(\.isHexDigit) else { return name }
        return "SenseCAP Indicator (\(address))"
    }
}

/// Failure modes `IndicatorProvisioningClient.provision(_:ssid:passPhrase:to:)`
/// can throw, one per stage of the pairing flow (see that method's doc
/// comment for the stage order).
enum IndicatorProvisioningError: LocalizedError {
    /// `ESPDevice.connect()` didn't reach `.connected` — either it
    /// reported `.failedToConnect` (wraps the SDK's own `ESPSessionError`,
    /// e.g. a wrong proof-of-possession or a BLE-level failure) or the
    /// device disconnected before the handshake finished.
    case connectionFailed(String)
    /// The custom `"sensecap-creds"` protocomm endpoint
    /// (net/provisioning.c's `custom_prov_data_handler()`) rejected the
    /// SenseCAP credentials, or the BLE call carrying them failed
    /// outright. Carries whatever text the device or SDK returned.
    case credentialsRejected(String)
    /// `ESPDevice.provision(ssid:passPhrase:)` reported `.failure` — the
    /// device accepted the custom data above but couldn't join the given
    /// Wi-Fi network (wrong password, AP out of range, etc).
    case wifiProvisioningFailed(String)

    /// The user-facing message for this error, in the user's language.
    var errorDescription: String? {
        switch self {
        case .connectionFailed(let message):
            return String(localized: "Could not connect to the device: \(message)")
        case .credentialsRejected(let message):
            return String(localized: "The device rejected the SenseCAP credentials: \(message)")
        case .wifiProvisioningFailed(let message):
            return String(localized: "The device could not join that Wi-Fi network: \(message)")
        }
    }
}

/// Discovers SenseCAP Indicators advertising themselves over BLE in
/// provisioning mode, and carries out the full pairing handshake with
/// one: connect, send this app's already-saved SenseCAP credentials to
/// its custom protocomm endpoint, then hand it Wi-Fi credentials so it
/// can join the network and start the dashboard — the same
/// "already-onboarded phone hands credentials to a companion device"
/// role `WatchConnectivityManager` plays for the paired Apple Watch, just
/// over BLE instead of WatchConnectivity (see seeed_studio/indicator/README.md's
/// "Credential provisioning" for the full design, and
/// seeed_studio/shared/weather_core/net/provisioning.c for the device-side counterpart to
/// this file).
///
/// Built on Espressif's own ESPProvision SDK (added as a Swift Package —
/// see `ios/project.yml`'s doc comment on the packages: block for why
/// this is a deliberate, documented exception to this repo's usual
/// "Apple frameworks only" rule) rather than a hand-rolled protocomm/BLE
/// client: pairing needs a full session-security handshake (encrypted
/// key exchange gated by a shared proof-of-possession string) before any
/// credentials can be exchanged at all, and Espressif's SDK is the
/// verified, official implementation of that protocol.
///
/// `@MainActor`-isolated, like `WatchConnectivityManager` itself —
/// `discovered`/`isScanning` are read directly by `AddIndicatorView`'s
/// body. The SDK's own completion handlers are NOT guaranteed to land on
/// the main queue (confirmed on hardware: `connect(_:)`'s does not — see
/// its doc comment below), so every closure passed to the SDK is
/// `@Sendable` and any MainActor-state mutation inside one is hopped
/// back explicitly via `Task { @MainActor in ... }` rather than assumed.
@MainActor
@Observable
final class IndicatorProvisioningClient: NSObject {
    /// Must match seeed_studio/shared/weather_core/net/provisioning.c's
    /// `build_service_name()` — every Indicator in provisioning mode
    /// advertises a BLE device name starting with this prefix, which is
    /// how `ESPProvisionManager.searchESPDevices()` tells "an Indicator
    /// waiting to be paired" apart from unrelated BLE devices nearby.
    private static let devicePrefix = "PROV_"

    /// Must match net/provisioning.c's `PROVISIONING_POP` — the fixed
    /// proof-of-possession string the device requires before it will
    /// complete the protocomm security handshake. Shared across every
    /// Indicator (not per-device), which is a real trade-off — anyone
    /// who has read this source can pair with any Indicator that's
    /// currently advertising — but matches this feature's actual threat
    /// model: pairing mode only runs for a brand-new or explicitly
    /// reset device, sitting in Bluetooth range, for the short window
    /// before its owner completes setup.
    // `nonisolated`: read from `getProofOfPossesion(forDevice:completionHandler:)`
    // below, which is itself `nonisolated` (called off the main thread by
    // the SDK) — an immutable `static let` is safe to read from any
    // thread, but a `@MainActor` class's static members are themselves
    // MainActor-isolated by default unless told otherwise.
    private nonisolated static let proofOfPossession = "abcd1234"

    /// Must match net/provisioning.c's `CUSTOM_ENDPOINT_NAME` — the
    /// protocomm endpoint the device registers to receive SenseCAP
    /// credentials. Wi-Fi credentials do NOT go through this endpoint;
    /// they use the SDK's own built-in Wi-Fi-config protobuf endpoint via
    /// `ESPDevice.provision(ssid:passPhrase:)` below.
    private static let customEndpointName = "sensecap-creds"

    /// Indicators discovered so far, in discovery order.
    /// `AddIndicatorView` observes this directly.
    private(set) var discovered: [DiscoveredIndicator] = []

    /// True while a BLE scan is in progress — drives `AddIndicatorView`'s
    /// spinner. `ESPProvisionManager.searchESPDevices()` is a one-shot
    /// scan-for-N-seconds call (not a start/stop pair the way the old
    /// mDNS `NetServiceBrowser` was), so this simply tracks whether that
    /// call's completion handler has fired yet.
    private(set) var isScanning = false

    /// Longest wait for a display's list of Wi-Fi networks, in seconds. A
    /// search takes about 3; the SDK never answers if the connection drops
    /// during one.
    private static let networkSearchTimeout = 20

    /// The device with an open, secure connection, or nil.
    private var connectedDevice: ESPDevice?

    /// Starts a BLE scan for advertising Indicators, replacing whatever
    /// was in `discovered` from any previous scan. Safe to call again
    /// once a scan completes (e.g. a pull-to-refresh on `AddIndicatorView`).
    func startScanning() {
        discovered = []
        isScanning = true
        ESPProvisionManager.shared.searchESPDevices(
            devicePrefix: Self.devicePrefix,
            transport: .ble,
            security: .secure
        ) { @Sendable [weak self] deviceList, _ in
            // `@Sendable` (see the doc comment on `connect(_:)` below for
            // why): can't touch `self`'s MainActor-isolated properties
            // directly from here, so hop back explicitly rather than
            // relying on this callback happening to land on the main
            // queue — searchESPDevices() appears to in practice, but
            // connect()/sendData()/provision() below do not, and there's
            // no documented guarantee either way. `deviceList` is boxed
            // to cross into the `Task` below: `[ESPDevice]?` isn't
            // `Sendable` (it's a plain class from a third-party SDK), but
            // it's safe here since nothing touches it concurrently — the
            // background closure that received it does nothing else with
            // it, and the `Task` body below is the only reader.
            let deviceListBox = UncheckedBox(value: deviceList)
            Task { @MainActor [weak self] in
                guard let self else { return }
                self.isScanning = false
                self.discovered = (deviceListBox.value ?? []).map { DiscoveredIndicator(name: $0.name, device: $0) }
            }
        }
    }

    /// Stops an in-progress BLE scan — call when the discovery screen is
    /// dismissed, so the scan doesn't keep running (and draining battery)
    /// in the background.
    func stopScanning() {
        ESPProvisionManager.shared.stopESPDevicesSearch()
        isScanning = false
    }

    /// Asks a device which Wi-Fi networks it can see, connecting to it first
    /// if need be. It stays connected, for `provision` or another search:
    /// call `disconnect()` when finished with it.
    /// - Parameter indicator: The discovered device to ask.
    /// - Returns: The networks' names, strongest first; empty if it found none.
    /// - Throws: `IndicatorProvisioningError.connectionFailed` if the device
    ///   can't be reached or doesn't answer in time, or `CancellationError`
    ///   if the task was cancelled.
    func searchNetworks(with indicator: DiscoveredIndicator) async throws -> [String] {
        let device = indicator.device
        do {
            try await ensureConnected(device)
            let found = try await findAccessPoints(device)
            try Task.checkCancellation()
            return WiFiNetworkList.names(from: found)
        } catch {
            disconnect()
            throw error
        }
    }

    /// Closes the connection, if there is one. The device then waits to be
    /// paired again.
    func disconnect() {
        connectedDevice?.disconnect()
        connectedDevice = nil
    }

    /// Connects, unless this device already is.
    /// - Parameter device: The device to connect to.
    /// - Throws: As `connect(_:)`, or `CancellationError` if the task was
    ///   cancelled meanwhile.
    private func ensureConnected(_ device: ESPDevice) async throws {
        if connectedDevice === device { return }
        disconnect()
        device.bleDelegate = ConnectionWatcher { [weak self] in
            Task { @MainActor [weak self] in self?.connectedDevice = nil }
        }
        try await connect(device)
        connectedDevice = device
        try Task.checkCancellation() // the caller then disconnects
    }

    /// Runs one search for Wi-Fi networks on a device.
    /// - Parameter device: The connected device.
    /// - Returns: Every access point it found.
    /// - Throws: `IndicatorProvisioningError.connectionFailed` if the search
    ///   fails or takes longer than `networkSearchTimeout`.
    private func findAccessPoints(_ device: ESPDevice) async throws -> [FoundAccessPoint] {
        try await withCheckedThrowingContinuation { (continuation: CheckedContinuation<[FoundAccessPoint], Error>) in
            let resume = ResumeOnce(continuation)
            // `@Sendable` for the same reason as in `connect(_:)`.
            device.scanWifiList { @Sendable networks, error in
                if let networks {
                    resume.resume(returning: networks.map { FoundAccessPoint(name: $0.ssid, signal: Int($0.rssi)) })
                } else if let error, case .emptyResultCount = error {
                    resume.resume(returning: [])
                } else {
                    resume.resume(throwing: IndicatorProvisioningError.connectionFailed(error?.localizedDescription ?? ""))
                }
            }
            Task {
                try? await Task.sleep(for: .seconds(Self.networkSearchTimeout))
                resume.resume(throwing: IndicatorProvisioningError.connectionFailed(""))
            }
        }
    }

    /// Carries out the full pairing handshake with `indicator`, in the
    /// order net/provisioning.c's `provisioning_start_ble()` doc comment
    /// requires: connect if `searchNetworks(with:)` hasn't already (session
    /// security handshake, gated by `proofOfPossession`), THEN send SenseCAP credentials to the custom
    /// endpoint, THEN send Wi-Fi credentials. That order matters — once
    /// Wi-Fi provisioning succeeds the device tears down its entire
    /// protocomm service (the custom endpoint included) and reboots
    /// straight into the dashboard, so anything sent to the custom
    /// endpoint after that point would never arrive.
    ///
    /// - Parameters:
    ///   - credentials: This app's already-saved SenseCAP credentials.
    ///   - ssid: The Wi-Fi network name for the Indicator to join.
    ///   - passPhrase: That network's password (empty string for an open network).
    ///   - indicator: The discovered device to pair with.
    /// - Throws: `IndicatorProvisioningError` if any stage fails.
    func provision(_ credentials: Credentials, ssid: String, passPhrase: String, to indicator: DiscoveredIndicator) async throws {
        let device = indicator.device
        do {
            try await ensureConnected(device)
            if PairableDeviceName.isReTerminal(indicator.name) {
                await sendPreferences(to: device)
            }
            try await sendCredentials(credentials, to: device)
            try await provisionWiFi(ssid: ssid, passPhrase: passPhrase, on: device)
        } catch {
            disconnect() // so that another attempt starts afresh
            throw error
        }
    }

    /// Runs `ESPDevice.connect()`'s security handshake to completion.
    /// `self` is passed as the `ESPDeviceConnectionDelegate` (see the
    /// extension below) to supply `proofOfPossession` when the SDK asks
    /// for it partway through.
    ///
    /// The completion closure below is marked `@Sendable` deliberately —
    /// confirmed on hardware, not a defensive guess: ESPProvision invokes
    /// it from CoreBluetooth's own delegate queue
    /// (`ESPBleTransport.peripheral(_:didUpdateValueFor:error:)` →
    /// `ESPSession.initialize()`), not the main thread, while this
    /// closure, written inside this `@MainActor` class with no
    /// `@Sendable` annotation, would otherwise be implicitly compiled as
    /// MainActor-isolated (closures inherit their enclosing context's
    /// isolation by default). Swift then inserts a runtime check that
    /// the closure is running on the Main Actor's executor before letting
    /// it proceed — and since it never actually is, that check trapped
    /// with `EXC_BREAKPOINT` (`swift_task_checkIsolatedSwift` →
    /// `dispatch_assert_queue_fail`), crashing the app the moment
    /// `connect()`'s BLE session handshake completed. `@Sendable` here is
    /// safe because the closure only touches `resume`
    /// (`ResumeOnce`, thread-safe via its own lock) — no MainActor state.
    ///
    /// - Parameter device: The device to connect to.
    /// - Throws: `IndicatorProvisioningError.connectionFailed` if the
    ///   handshake fails or the device disconnects before it finishes.
    private func connect(_ device: ESPDevice) async throws {
        try await withCheckedThrowingContinuation { (continuation: CheckedContinuation<Void, Error>) in
            let resume = ResumeOnce(continuation)
            device.connect(delegate: self) { @Sendable status in
                switch status {
                case .connected:
                    resume.resume(returning: ())
                case .failedToConnect(let error):
                    resume.resume(throwing: IndicatorProvisioningError.connectionFailed(error.localizedDescription))
                case .disconnected:
                    resume.resume(throwing: IndicatorProvisioningError.connectionFailed(String(localized: "Disconnected before pairing finished.")))
                }
            }
        }
    }

    /// Sends this app's display settings to a reTerminal E1002. They're a
    /// convenience, so a failure is ignored: pairing goes on and the device
    /// uses its defaults.
    /// - Parameter device: The already-connected reTerminal.
    private func sendPreferences(to device: ESPDevice) async {
        guard let payload = DevicePreferencesMessage.encode(DevicePreferencesMessage.fields()) else { return }
        _ = try? await withCheckedThrowingContinuation { (continuation: CheckedContinuation<Void, Error>) in
            let resume = ResumeOnce(continuation)
            // `@Sendable` for the same reason as in `connect(_:)`.
            device.sendData(path: DevicePreferencesMessage.endpointName, data: payload) { @Sendable _, _ in
                resume.resume(returning: ())
            }
        }
    }

    /// The language this app's UI is shown in, as a BCP 47 tag: the
    /// localization iOS picked from the user's preferred languages and the
    /// app's own (`"en"`, `"fr"`, `"de"`, `"es"`, `"it"`, `"nl"`, `"pt-BR"`,
    /// `"pt-PT"`). Sent to the Indicator at pairing so it matches the phone;
    /// the firmware treats anything it doesn't recognize as English.
    static var appLanguageTag: String {
        Bundle.main.preferredLocalizations.first ?? "en"
    }

    /// Sends `credentials` as JSON to the device's custom
    /// `"sensecap-creds"` protocomm endpoint — the same
    /// `{device_eui, api_id, api_key, language}` shape
    /// net/provisioning.c's `custom_prov_data_handler()` expects — and
    /// checks its plain-text `"SUCCESS"` reply (that handler's only two
    /// possible replies are `"SUCCESS"` and `"ERROR"`, both `strdup()`'d
    /// C strings with no surrounding JSON).
    ///
    /// - Parameters:
    ///   - credentials: The credentials to send.
    ///   - device: The already-connected device to send them to.
    /// - Throws: `IndicatorProvisioningError.credentialsRejected` if the
    ///   BLE call fails or the device replies with anything but `"SUCCESS"`.
    private func sendCredentials(_ credentials: Credentials, to device: ESPDevice) async throws {
        let payload = try JSONSerialization.data(withJSONObject: [
            "device_eui": credentials.deviceEUI,
            "api_id": credentials.apiID,
            "api_key": credentials.apiKey,
            // The Indicator has no language setting of its own, so it adopts
            // the language this app is running in (format/i18n.h there).
            "language": Self.appLanguageTag,
        ])
        let response: Data? = try await withCheckedThrowingContinuation { (continuation: CheckedContinuation<Data?, Error>) in
            let resume = ResumeOnce(continuation)
            // `@Sendable` for the same reason as `connect(_:)`'s
            // completion closure above — this one hasn't been directly
            // observed crashing on hardware yet (the crash happened at
            // the connect() stage, before this code ever runs), but
            // it's structurally identical and there's no reason to
            // assume the SDK's BLE data-transfer path hops to the main
            // queue when its session-handshake path doesn't.
            device.sendData(path: Self.customEndpointName, data: payload) { @Sendable data, error in
                if let error {
                    resume.resume(throwing: IndicatorProvisioningError.credentialsRejected(error.localizedDescription))
                } else {
                    resume.resume(returning: data)
                }
            }
        }
        // net/provisioning.c's custom_prov_data_handler() deliberately
        // sets *outlen to strlen(response) + 1, including the C string's
        // NUL terminator — so the raw bytes decode to "SUCCESS\0"/"ERROR\0",
        // not "SUCCESS"/"ERROR". Confirmed on hardware: without this
        // trim, the comparison below always failed even on a genuine
        // "SUCCESS" reply (the trailing NUL is invisible when the string
        // is later interpolated into an error message, which is
        // deceptive — it *looks* like an exact match failing for no
        // reason unless you know to look for the extra byte).
        let replyText = (response.flatMap { String(data: $0, encoding: .utf8) } ?? "")
            .trimmingCharacters(in: CharacterSet(charactersIn: "\0"))
        guard replyText == "SUCCESS" else {
            throw IndicatorProvisioningError.credentialsRejected(replyText.isEmpty ? String(localized: "no response", comment: "Shown when the Indicator sent back nothing") : replyText)
        }
    }

    /// Sends Wi-Fi credentials via the SDK's built-in provisioning
    /// endpoint. `ESPDevice.provision(ssid:passPhrase:)`'s completion
    /// handler fires **twice** on the successful path — `.configApplied`
    /// first (the device has accepted and is applying the config, but
    /// hasn't confirmed it can actually join the network yet), then
    /// `.success` or `.failure` once it has actually tried to connect —
    /// so `.configApplied` is deliberately ignored here rather than
    /// resolving the continuation on it.
    ///
    /// - Parameters:
    ///   - ssid: The Wi-Fi network name for the device to join.
    ///   - passPhrase: That network's password (empty string for an open network).
    ///   - device: The already-connected, already-credentialed device.
    /// - Throws: `IndicatorProvisioningError.wifiProvisioningFailed` if
    ///   the device reports it could not join that network.
    private func provisionWiFi(ssid: String, passPhrase: String, on device: ESPDevice) async throws {
        try await withCheckedThrowingContinuation { (continuation: CheckedContinuation<Void, Error>) in
            let resume = ResumeOnce(continuation)
            // `@Sendable` for the same reason as `connect(_:)`'s
            // completion closure above.
            device.provision(ssid: ssid, passPhrase: passPhrase) { @Sendable status in
                switch status {
                case .configApplied:
                    break
                case .success:
                    resume.resume(returning: ())
                case .failure(let error):
                    resume.resume(throwing: IndicatorProvisioningError.wifiProvisioningFailed(error.localizedDescription))
                }
            }
        }
    }
}

/// Tells `IndicatorProvisioningClient` when a device's connection has closed.
/// The SDK keeps treating the session as open afterwards.
private final class ConnectionWatcher: ESPBLEDelegate {
    /// Called when the connection closes, on whichever thread the SDK uses.
    private let onClosed: @Sendable () -> Void

    /// - Parameter onClosed: Called when the connection closes.
    init(onClosed: @escaping @Sendable () -> Void) {
        self.onClosed = onClosed
    }

    /// `ESPBLEDelegate` callback: nothing to do, as `connect(_:)` waits for the secure session.
    func peripheralConnected() {}

    /// `ESPBLEDelegate` callback: the connection closed.
    /// - Parameters:
    ///   - peripheral: The Bluetooth device (unused).
    ///   - error: Why, or nil if the app closed it (unused).
    func peripheralDisconnected(peripheral: CBPeripheral, error: Error?) {
        onClosed()
    }

    /// `ESPBLEDelegate` callback: nothing to do, as `connect(_:)` reports it.
    /// - Parameters:
    ///   - peripheral: The Bluetooth device (unused).
    ///   - error: Why (unused).
    func peripheralFailedToConnect(peripheral: CBPeripheral?, error: Error?) {}
}

/// Wraps a non-`Sendable` value (an `ESPDevice`/`[ESPDevice]?` here — a
/// plain class from a third-party SDK with no `Sendable` conformance of
/// its own) so it can cross an actor boundary — e.g. into a
/// `Task { @MainActor in ... }` closure. `@unchecked` since the compiler
/// can't verify this on its own; safe wherever it's actually used in
/// this file because the value is handed off once (never read
/// concurrently from two places at once) before the receiving side reads it.
private struct UncheckedBox<T>: @unchecked Sendable {
    /// The wrapped value.
    let value: T
}

/// Makes a `CheckedContinuation` safe to resume from a completion handler
/// that might fire more than once for what looks like a single call —
/// confirmed behavior, not hypothetical, for ESPProvision's BLE
/// completion handlers: `ESPDevice.connect()`/`.provision()`/`.sendData()`
/// all store their `completionHandler` as a persistent property internally
/// rather than a true one-shot callback (see `ESPDevice.swift`'s
/// `bleConnectionStatusHandler` and friends), so an unexpected extra
/// invocation — e.g. a BLE disconnect firing right as the Indicator
/// reboots into its dashboard after a successful Wi-Fi provision, racing
/// the SDK's own success callback — is a real, reachable scenario, not an
/// edge case worth ignoring. A bare `CheckedContinuation` traps
/// ("resumed multiple times") on a second resume; this wrapper instead
/// silently drops any resume after the first, which is the correct
/// behavior here since whichever `async` call is awaiting it has already
/// returned by that point. A plain `NSLock` guards the "already resumed"
/// flag since these completion handlers aren't documented to always land
/// on the same thread as each other.
///
/// `@unchecked Sendable`: needs to be captured by the `@Sendable`
/// completion closures above (see `connect(_:)`'s doc comment for why
/// those are `@Sendable`), and every stored property here is either
/// immutable (`continuation`) or guarded by `lock` (`hasResumed`) — the
/// compiler can't see that itself, hence `@unchecked`.
private final class ResumeOnce<T: Sendable>: @unchecked Sendable {
    /// The continuation being guarded.
    private let continuation: CheckedContinuation<T, Error>
    /// Guards `hasResumed`.
    private let lock = NSLock()
    /// True once `continuation` has been resumed.
    private var hasResumed = false

    /// - Parameter continuation: The continuation to guard. Must not have
    ///   already been resumed.
    init(_ continuation: CheckedContinuation<T, Error>) {
        self.continuation = continuation
    }

    /// Resumes the wrapped continuation with `value`, or does nothing if
    /// it (or `resume(throwing:)`) was already called once before.
    ///
    /// - Parameter value: The value to return to the awaiting caller.
    func resume(returning value: T) {
        lock.lock()
        defer { lock.unlock() }
        guard !hasResumed else { return }
        hasResumed = true
        continuation.resume(returning: value)
    }

    /// Resumes the wrapped continuation by throwing `error`, or does
    /// nothing if it (or `resume(returning:)`) was already called once
    /// before.
    ///
    /// - Parameter error: The error to throw in the awaiting caller.
    func resume(throwing error: Error) {
        lock.lock()
        defer { lock.unlock() }
        guard !hasResumed else { return }
        hasResumed = true
        continuation.resume(throwing: error)
    }
}

// ESPProvision calls back into this delegate mid-handshake to obtain the
// proof-of-possession (and, for its SRP-based `.secure2` mode, a
// username — unused here since this app connects with `.secure`) needed
// to complete the protocomm session security handshake — from the same
// non-main BLE delegate queue as `connect(_:)`'s completion closure (see
// its doc comment above for the crash that confirmed this). Both methods
// are `nonisolated` rather than left implicitly `@MainActor` (the
// default for a member of this class) for exactly that reason: a
// `nonisolated` method has no actor to assert it's running on, so it can
// be called from any thread. Safe here since neither body touches this
// class's MainActor-isolated stored properties — only the immutable
// `Self.proofOfPossession` constant and the SDK-provided
// `completionHandler`.
//
// `ESPDeviceConnectionDelegate` predates Swift concurrency and isn't
// `@MainActor`/`Sendable`-annotated, so this conformance also needs
// closure parameters are used safely — same reasoning as the old
// `NetServiceBrowserDelegate`/`NetServiceDelegate` conformances this file
// used to have.
extension IndicatorProvisioningClient: ESPDeviceConnectionDelegate {
    /// `ESPDeviceConnectionDelegate` callback: supplies the proof-of-possession.
    /// (The method name's spelling is the SDK's.)
    /// - Parameters:
    ///   - forDevice: The device being connected to (unused).
    ///   - completionHandler: Called with `proofOfPossession`.
    nonisolated func getProofOfPossesion(forDevice: ESPDevice, completionHandler: @escaping (String) -> Void) {
        completionHandler(Self.proofOfPossession)
    }

    /// `ESPDeviceConnectionDelegate` callback: there is no username in `.secure` mode.
    /// - Parameters:
    ///   - forDevice: The device being connected to (unused).
    ///   - completionHandler: Called with nil.
    nonisolated func getUsername(forDevice: ESPDevice, completionHandler: @escaping (String?) -> Void) {
        completionHandler(nil)
    }
}
