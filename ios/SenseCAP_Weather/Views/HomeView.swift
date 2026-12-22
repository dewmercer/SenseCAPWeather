// ios/SenseCAP_Weather/Views/HomeView.swift
//
// Purpose:
//   The signed-in app's three-page pager: dashboard, station forecast, local forecast.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import SwiftUI

/// The credentialed app's root — a horizontally swipeable three-page pager:
/// the tile dashboard, the station forecast, then (swipe left again) the
/// local forecast. SenseCAP_WeatherApp shows this in place of DashboardView
/// once onboarding is done. On the web dashboard the forecast is a section
/// below the tiles on the same page; there's no room for that on an iPhone
/// screen, so it's a swipe away instead — each page keeps its own
/// NavigationStack/toolbar, same as how DashboardView was already
/// structured before this became a pager.
struct HomeView: View {
    /// Which page of the pager is currently showing (0 = dashboard,
    /// 1 = station forecast, 2 = local forecast).
    @State private var selectedPage = ScreenshotMode.page ?? 0

    /// The swipeable pages, plus the screenshot tour's page turning.
    var body: some View {
        TabView(selection: $selectedPage) {
            DashboardView()
                .tag(0)
            ForecastView()
                .tag(1)
            LocalForecastView()
                .tag(2)
        }
        .tabViewStyle(.page)
        // ScreenshotMode's preview-video tour (Debug builds only): once the
        // dashboard's part is done, page on to each forecast in turn.
        .onReceive(NotificationCenter.default.publisher(for: ScreenshotMode.tourForecastsNotification)) { _ in
            Task {
                withAnimation { selectedPage = 1 }
                try? await Task.sleep(for: .seconds(3.5))
                withAnimation { selectedPage = 2 }
            }
        }
    }
}

#Preview {
    HomeView()
        .environment(CredentialsStore())
}
