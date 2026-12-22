// macos/SenseCAP_Weather/Views/AboutView.swift
//
// Purpose:
//   The Settings screen's About page: version, source code link and data source
//   credits.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import SwiftUI

/// The Settings screen's "About" page: the app's name, version and build,
/// that it's open source (with a link to its source code on GitHub), and the
/// services its weather data comes from, each credited and linked.
/// Mirrors ios/SenseCAP_Weather/Views/AboutView.swift, without the
/// iOS-only inline title style.
struct AboutView: View {
    /// The project's GitHub repository, opened by "View the Source on GitHub".
    static let repositoryURL = URL(string: "https://github.com/dewmercer/SenseCAPWeather")!

    /// A weather data service credited on this page.
    private struct DataSource {
        /// The service's name (a proper noun, so never translated).
        let name: String
        /// What the app uses it for; also the String Catalog key.
        let usage: LocalizedStringKey
        /// The service's website, opened when its row is selected.
        let url: URL
    }

    /// Every service the app pulls data from, in the order shown. Keep in step
    /// with the other platforms' About pages, the web dashboard's footer and
    /// the READMEs. Open-Meteo's CC BY 4.0 licence requires this credit.
    private static let dataSources: [DataSource] = [
        DataSource(name: "SenseCAP", usage: "Station readings and history", url: URL(string: "https://sensecap.seeed.cc")!),
        DataSource(name: "National Weather Service", usage: "Forecasts and weather alerts for the United States", url: URL(string: "https://www.weather.gov")!),
        DataSource(name: "Open-Meteo", usage: "Air quality, and forecasts outside the US or from a chosen model (CC BY 4.0)", url: URL(string: "https://open-meteo.com")!),
        DataSource(name: "RainViewer", usage: "Radar imagery", url: URL(string: "https://www.rainviewer.com")!),
    ]

    /// The marketing version (CFBundleShortVersionString, e.g. "1.0.0"),
    /// or "?" if the Info.plist has none.
    private var version: String {
        Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String ?? "?"
    }

    /// The build number (CFBundleVersion, e.g. "1"), or "?" if the Info.plist has none.
    private var build: String {
        Bundle.main.object(forInfoDictionaryKey: "CFBundleVersion") as? String ?? "?"
    }

    /// The page's list: app name and version, open-source link and data sources.
    var body: some View {
        List {
            Section {
                VStack(spacing: 8) {
                    Image(systemName: "cloud.sun.fill")
                        .font(.system(size: 48))
                        .symbolRenderingMode(.hierarchical)
                        .foregroundStyle(.tint)
                    Text("SenseCAP Weather")
                        .font(.title2.bold())
                    Text("Version \(version) (\(build))")
                        .font(.subheadline)
                        .foregroundStyle(.secondary)
                        .textSelection(.enabled)
                }
                .frame(maxWidth: .infinity)
                .padding(.vertical, 8)
            }
            .listRowBackground(Color.clear)

            Section {
                Text("SenseCAP Weather is open source, released under the MIT License. Its source code, for every platform it runs on, is on GitHub.")
                Link(destination: Self.repositoryURL) {
                    Label("View the Source on GitHub", systemImage: "chevron.left.forwardslash.chevron.right")
                }
            } header: {
                Text("Open Source")
            }

            Section {
                ForEach(Self.dataSources, id: \.name) { source in
                    Link(destination: source.url) {
                        VStack(alignment: .leading, spacing: 2) {
                            Text(source.name)
                            Text(source.usage)
                                .font(.caption)
                                .foregroundStyle(.secondary)
                        }
                    }
                }
            } header: {
                Text("Data Sources")
            } footer: {
                Text("The weather data comes from these services. Select one to open its website.")
            }
        }
        .navigationTitle("About")
    }
}

#Preview {
    NavigationStack { AboutView() }
}
