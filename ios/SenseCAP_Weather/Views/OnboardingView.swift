// ios/SenseCAP_Weather/Views/OnboardingView.swift
//
// Purpose:
//   The first-run sign-in screen: setup guide, shared-credentials offer and the
//   credentials form, verified against SenseCAP before saving.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import SwiftUI

/// First-run credential prompt. Runs exactly once — CredentialsStore.save()
/// persists to Keychain/UserDefaults, so SenseCAP_WeatherApp switches straight
/// to DashboardView on every later launch.
struct OnboardingView: View {
    /// Shared credentials store; `save(_:)` here triggers the app to swap
    /// this view out for `HomeView`.
    @Environment(CredentialsStore.self) private var credentialsStore

    /// User-entered device EUI, trimmed before use.
    @State private var deviceEUI = ""
    /// User-entered SenseCAP application/API ID, trimmed before use.
    @State private var apiID = ""
    /// User-entered SenseCAP API key, trimmed before use.
    @State private var apiKey = ""
    /// Whether a verify-and-save attempt is currently in flight (disables
    /// the submit button and shows a spinner in its place).
    @State private var isVerifying = false
    /// Message to show if the last verify attempt failed, or nil.
    @State private var errorMessage: String?
    /// Whether the first-run SetupGuideView has been shown and dismissed;
    /// until it has, this view shows the guide instead of the form.
    @AppStorage(SetupGuideView.seenKey) private var hasSeenSetupGuide = false
    /// Whether the guide is open as a sheet from the form's "How do I find these?" link.
    @State private var showingGuide = false
    /// Whether to share the credentials with the user's other Apple devices
    /// once they're saved; starts from the stored preference.
    @State private var shareAcrossDevices = true
    /// Shared credentials from the user's other devices on offer ("Use saved
    /// station?"), or nil to show the guide/form.
    @State private var offer: Credentials?
    /// Whether `offer` and `shareAcrossDevices` have been read from the
    /// store yet (once, when this view first appears).
    @State private var hasLoadedState = false

    /// Whether all three fields have non-blank content, enabling the submit button.
    private var canSubmit: Bool {
        !deviceEUI.trimmingCharacters(in: .whitespaces).isEmpty
            && !apiID.trimmingCharacters(in: .whitespaces).isEmpty
            && !apiKey.trimmingCharacters(in: .whitespaces).isEmpty
    }

    /// The offer, the guide or the form, according to the current state.
    var body: some View {
        if !hasLoadedState {
            // Read once before showing anything, so the guide doesn't flash
            // up before the offer replaces it.
            Color.clear.onAppear {
                offer = credentialsStore.sharedOffer
                shareAcrossDevices = credentialsStore.sharesAcrossDevices
                hasLoadedState = true
            }
        } else if let offer {
            SharedCredentialsOfferView(credentials: offer, isVerifying: isVerifying,
                                       onUse: { Task { await useOffer(offer) } },
                                       onEnterDifferent: { self.offer = nil })
        } else if hasSeenSetupGuide {
            form
        } else {
            SetupGuideView(buttonTitle: "Continue") { hasSeenSetupGuide = true }
                // ScreenshotMode's preview-video tour: show the guide briefly,
                // then continue as if "Continue" had been tapped.
                .task {
                    guard ScreenshotMode.isDemo else { return }
                    try? await Task.sleep(for: .seconds(2.5))
                    withAnimation { hasSeenSetupGuide = true }
                }
        }
    }

    /// The credentials form: Device EUI, Application ID and API Key, verified
    /// with a live SenseCAP request before they're saved.
    private var form: some View {
        NavigationStack {
            Form {
                Section {
                    Label("Connect your SenseCAP weather station", systemImage: "sensor.fill")
                        .font(.headline)
                    Text("Found in the SenseCAP Portal under your device, and under Security → Access API keys.")
                        .font(.footnote)
                        .foregroundStyle(.secondary)
                    Text("Tip: rather than typing these in, email the Device EUI, Application ID and API Key to yourself, open the email on this device, and copy and paste each one into its field.")
                        .font(.footnote)
                        .foregroundStyle(.secondary)
                    Button("How do I find these?") { showingGuide = true }
                        .font(.footnote)
                }
                .listRowBackground(Color.clear)

                Section("Device") {
                    TextField("Device EUI", text: $deviceEUI)
                        .textInputAutocapitalization(.characters)
                        .autocorrectionDisabled()
                }

                Section {
                    TextField("Application ID", text: $apiID)
                        .textInputAutocapitalization(.never)
                        .autocorrectionDisabled()
                    SecureField("API Key", text: $apiKey)
                        // Preview-video tour only: a one-time-code field, so
                        // iOS doesn't offer to save the stand-in key as a
                        // password over the dashboard.
                        .textContentType(ScreenshotMode.isDemo ? .oneTimeCode : nil)
                } header: {
                    Text("SenseCAP API Credentials")
                } footer: {
                    // How to get the API ID/key, spelled out where they're entered
                    // (the same text as the setup guide's step 3).
                    VStack(alignment: .leading, spacing: 4) {
                        Text("How to create an API key")
                            .fontWeight(.semibold)
                        Text("Sign in to the SenseCAP Portal and open \"Security → Access API keys\". Choose \"Create Access Key\", then copy its \"API ID\" (the Application ID here) and its \"Access API key\" (the API Key).")
                    }
                }

                Section {
                    Toggle("Share with my other devices", isOn: $shareAcrossDevices)
                } footer: {
                    Text("Uses iCloud Keychain. Your API key stays end-to-end encrypted.")
                }

                if let errorMessage {
                    Section {
                        Label(errorMessage, systemImage: "exclamationmark.triangle.fill")
                            .foregroundStyle(.red)
                            .font(.footnote)
                    }
                }

                Section {
                    Button {
                        Task { await verifyAndSave() }
                    } label: {
                        HStack {
                            Spacer()
                            if isVerifying {
                                ProgressView()
                            } else {
                                Text("Get Started")
                                    .fontWeight(.semibold)
                            }
                            Spacer()
                        }
                    }
                    .disabled(!canSubmit || isVerifying)
                }
            }
            .navigationTitle("SenseCAP Weather")
            .task { await runDemo() }
            .sheet(isPresented: $showingGuide) {
                SetupGuideView(buttonTitle: "Done") { showingGuide = false }
            }
        }
    }

    /// ScreenshotMode's preview-video tour (Debug builds only; returns at
    /// once otherwise): types the stand-in values into the three fields, then
    /// signs in with ScreenshotMode's real credentials, held in memory only.
    private func runDemo() async {
        guard ScreenshotMode.isDemo, let credentials = ScreenshotMode.credentials else { return }
        try? await Task.sleep(for: .seconds(0.6))
        await type(ScreenshotMode.demoDeviceEUI) { deviceEUI = $0 }
        await type(ScreenshotMode.demoAPIID) { apiID = $0 }
        await type(ScreenshotMode.demoAPIKey) { apiKey = $0 }
        try? await Task.sleep(for: .seconds(0.5))
        await verifyAndSave(using: credentials)
    }

    /// Fills a field in one character at a time, like typing, for the
    /// preview-video tour. The field isn't focused, so no keyboard covers
    /// the form.
    ///
    /// - Parameters:
    ///   - text: The text to type.
    ///   - set: Stores the text typed so far in the field's state.
    private func type(_ text: String, set: (String) -> Void) async {
        var typed = ""
        for character in text {
            typed.append(character)
            set(typed)
            try? await Task.sleep(for: .seconds(0.045))
        }
        try? await Task.sleep(for: .seconds(0.25))
    }

    /// Validates the entered credentials by attempting a live SenseCAP
    /// fetch, and saves them (advancing past onboarding) only if it
    /// succeeds; otherwise populates `errorMessage`.
    ///
    /// - Parameter override: Credentials to verify instead of the fields'
    ///   contents; only the preview-video tour passes any (see `runDemo()`).
    private func verifyAndSave(using override: Credentials? = nil) async {
        errorMessage = nil
        isVerifying = true
        defer { isVerifying = false }

        let trimmed = override ?? Credentials(
            deviceEUI: deviceEUI.trimmingCharacters(in: .whitespaces),
            apiID: apiID.trimmingCharacters(in: .whitespaces),
            apiKey: apiKey.trimmingCharacters(in: .whitespaces)
        )
        let client = SenseCAPClient(credentials: trimmed)
        do {
            _ = try await client.fetchLatestReadings()
            credentialsStore.save(trimmed, share: shareAcrossDevices)
        } catch {
            errorMessage = (error as? LocalizedError)?.errorDescription ?? error.localizedDescription
        }
    }

    /// "Use These" on the offer screen: checks the shared credentials with a
    /// live SenseCAP fetch and saves them (still shared) if it succeeds.
    /// Otherwise goes to the form, with the reason shown above it.
    ///
    /// - Parameter shared: The shared credentials on offer.
    private func useOffer(_ shared: Credentials) async {
        isVerifying = true
        defer { isVerifying = false }
        do {
            _ = try await SenseCAPClient(credentials: shared).fetchLatestReadings()
            credentialsStore.save(shared, share: true)
        } catch {
            let reason = (error as? LocalizedError)?.errorDescription ?? error.localizedDescription
            errorMessage = String(localized: "The shared credentials didn't work. Enter new ones below.") + "\n" + reason
            hasSeenSetupGuide = true
            offer = nil
        }
    }
}

#Preview {
    OnboardingView()
        .environment(CredentialsStore())
}
