// ios/SenseCAP_Weather Watch App/Views/PairingPlaceholderView.swift
//
// Purpose:
//   PairingPlaceholderView, shown until the iPhone app has sent credentials.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import SwiftUI

/// Shown in place of DashboardView until credentials have arrived from the
/// iPhone app over WatchConnectivity (see Connectivity/WatchConnectivityManager.swift).
/// Unlike ios/'s OnboardingView, this app has no form of its own to fall
/// back to — see Models/Credentials.swift's doc comment for why.
struct PairingPlaceholderView: View {
    /// The icon and instruction text.
    var body: some View {
        VStack(spacing: 8) {
            Image(systemName: "iphone.and.arrow.forward")
                .font(.title2)
                .foregroundStyle(.secondary)
            Text("Open SenseCAP Weather on your iPhone to connect this watch.")
                .font(.footnote)
                .multilineTextAlignment(.center)
                .foregroundStyle(.secondary)
        }
        .padding()
    }
}

#Preview {
    PairingPlaceholderView()
}
