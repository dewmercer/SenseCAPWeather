// macos/SenseCAP_Weather/Views/SharedCredentialsOfferView.swift
// (Mirrors ios/SenseCAP_Weather/Views/SharedCredentialsOfferView.swift, plus
// the window's minimum size, matching OnboardingView's form.)
//
// Purpose:
//   The "Use saved station?" screen OnboardingView shows instead of the setup
//   guide when this device has no credentials but the user's other Apple
//   devices have shared some through iCloud Keychain.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import SwiftUI

/// Offers the shared credentials: "Use These" or "Enter Different
/// Credentials". OnboardingView does the verifying and saving.
struct SharedCredentialsOfferView: View {
    /// The shared credentials on offer; only the device EUI is shown.
    let credentials: Credentials
    /// Whether OnboardingView is checking them with SenseCAP (shows a
    /// spinner on "Use These" and disables both buttons).
    let isVerifying: Bool
    /// Called by "Use These".
    let onUse: () -> Void
    /// Called by "Enter Different Credentials".
    let onEnterDifferent: () -> Void

    /// The explanation and the two buttons.
    var body: some View {
        NavigationStack {
            VStack(spacing: 20) {
                Spacer()
                Image(systemName: "key.icloud.fill")
                    .font(.system(size: 52))
                    .symbolRenderingMode(.hierarchical)
                    .foregroundStyle(.tint)
                Text("Use saved station?")
                    .font(.title.bold())
                Text("Your other devices shared the credentials for station \(credentials.deviceEUI).")
                    .multilineTextAlignment(.center)
                    .foregroundStyle(.secondary)
                Spacer()
                Button(action: onUse) {
                    Group {
                        if isVerifying {
                            ProgressView()
                        } else {
                            Text("Use These")
                                .fontWeight(.semibold)
                        }
                    }
                    .frame(maxWidth: .infinity)
                }
                .buttonStyle(.borderedProminent)
                .controlSize(.large)
                Button("Enter Different Credentials", action: onEnterDifferent)
            }
            .disabled(isVerifying)
            .padding(24)
            .frame(maxWidth: 520)
            .navigationTitle("SenseCAP Weather")
        }
        .frame(minWidth: 420, minHeight: 480)
    }
}

#Preview {
    SharedCredentialsOfferView(credentials: Credentials(deviceEUI: "2CF7F1C0XXXXXXXX", apiID: "id", apiKey: "key"),
                               isVerifying: false, onUse: {}, onEnterDifferent: {})
}
