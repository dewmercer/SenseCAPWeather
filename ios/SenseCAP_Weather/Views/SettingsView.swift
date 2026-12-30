// ios/SenseCAP_Weather/Views/SettingsView.swift
//
// Purpose:
//   The Settings sheet and its pages: appearance, units, forecast source, wind arrows
//   and tile order.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import SwiftUI

/// The dashboard's Settings screen, opened from its ellipsis toolbar
/// button — a top-level list of two dedicated pages (Appearance, Units)
/// plus the destructive "Change Device / Credentials" action, replacing
/// the old flat overflow Menu that crammed all four pickers plus that
/// action into a single crowded dropdown.
struct SettingsView: View {
    /// Dismisses this sheet, bound to the "Done" toolbar button.
    @Environment(\.dismiss) private var dismiss
    /// The credentials store, for the "Share with my other devices" switch.
    @Environment(CredentialsStore.self) private var credentialsStore

    /// Set (after dismissing this sheet) by "Change Device / Credentials"
    /// below. DashboardView owns the actual confirmationDialog — bound in
    /// from there rather than declared here, since it needs to be visible
    /// over the dashboard itself once this sheet has closed, not tied to
    /// this sheet's own (about-to-be-gone) presentation.
    @Binding var showingResetConfirmation: Bool

    /// The dashboard's tiles in their current order, for the Tile Order
    /// page — passed in from DashboardView, which knows which tiles exist.
    let tiles: [TileOrderItem]

    /// Whether the "Add SenseCAP Indicator or ePaper Display" sheet (device discovery/pairing
    /// — see AddIndicatorView.swift) is open.
    @State private var showingAddIndicator = false

    /// The list of settings pages and actions.
    var body: some View {
        NavigationStack {
            List {
                Section {
                    NavigationLink {
                        AppearanceSettingsView()
                    } label: {
                        Label("Appearance", systemImage: "circle.lefthalf.filled")
                    }
                    NavigationLink {
                        UnitsSettingsView()
                    } label: {
                        Label("Units", systemImage: "ruler")
                    }
                    NavigationLink {
                        ForecastSourceSettingsView()
                    } label: {
                        Label("Forecast Source", systemImage: "cloud.sun")
                    }
                    NavigationLink {
                        WindArrowsSettingsView()
                    } label: {
                        Label("Wind Arrows", systemImage: "location.north")
                    }
                    NavigationLink {
                        TileOrderSettingsView(tiles: tiles)
                    } label: {
                        Label("Tile Order", systemImage: "square.grid.2x2")
                    }
                }
                Section {
                    Button {
                        showingAddIndicator = true
                    } label: {
                        Label("Add SenseCAP Indicator or ePaper Display", systemImage: "antenna.radiowaves.left.and.right")
                    }
                } footer: {
                    Text("Pair a SenseCAP Indicator or ePaper display to show your station's readings on it.")
                }
                Section {
                    Toggle(isOn: Binding(get: { credentialsStore.isSharing },
                                         set: { credentialsStore.setSharing($0) })) {
                        Label("Share with my other devices", systemImage: "key.icloud")
                    }
                } footer: {
                    Text("Uses iCloud Keychain. Turning this off removes the shared copy; your other devices stay signed in.")
                }
                Section {
                    Button(role: .destructive) {
                        // Dismiss first — the confirmationDialog belongs to
                        // DashboardView, underneath this sheet, so it needs
                        // this sheet out of the way before it can show.
                        dismiss()
                        showingResetConfirmation = true
                    } label: {
                        Label("Change Device / Credentials", systemImage: "gearshape")
                    }
                }
                Section {
                    NavigationLink {
                        AboutView()
                    } label: {
                        Label("About", systemImage: "info.circle")
                    }
                }
            }
            .navigationTitle("Settings")
            .navigationBarTitleDisplayMode(.inline)
            .sheet(isPresented: $showingAddIndicator) {
                AddIndicatorView()
            }
            .toolbar {
                ToolbarItem(placement: .topBarTrailing) {
                    Button("Done") { dismiss() }
                }
            }
        }
    }
}

/// The Settings screen's "Appearance" page — a single Light/Dark/System
/// picker, `.inline`-styled so it renders as tappable checkmark rows (the
/// standard List-embedded picker look) rather than the compact dropdown a
/// bare `Picker` defaults to outside a List.
struct AppearanceSettingsView: View {
    /// The user's chosen display theme, persisted under the "appTheme" key.
    @AppStorage("appTheme") private var theme = AppTheme.system

    /// The theme picker.
    var body: some View {
        List {
            // .labelsHidden() — see UnitsSettingsView's matching comment;
            // same duplication here, just against the page's own
            // navigationTitle instead of a Section header.
            Picker("Appearance", selection: $theme) {
                ForEach(AppTheme.allCases) { theme in
                    Label(theme.label, systemImage: theme.systemImage).tag(theme)
                }
            }
            .pickerStyle(.inline)
            .labelsHidden()
        }
        .navigationTitle("Appearance")
        .navigationBarTitleDisplayMode(.inline)
    }
}

/// The Settings screen's "Units" page — Temperature/Pressure/Wind Speed
/// pickers, one per section (same `.inline` styling as AppearanceSettingsView),
/// for the tiles/history charts and (on iOS/macOS) the forecast cards —
/// see UnitPreferences.swift.
struct UnitsSettingsView: View {
    /// The user's chosen display units — see UnitPreferences.swift.
    @AppStorage(UnitPreferenceKeys.temperature) private var temperatureUnit = UnitPreferenceKeys.defaultTemperature
    /// The chosen pressure unit.
    @AppStorage(UnitPreferenceKeys.pressure) private var pressureUnit = UnitPreferenceKeys.defaultPressure
    /// The chosen wind-speed unit.
    @AppStorage(UnitPreferenceKeys.speed) private var speedUnit = UnitPreferenceKeys.defaultSpeed
    /// The chosen rain unit.
    @AppStorage(UnitPreferenceKeys.rain) private var rainUnit = UnitPreferenceKeys.defaultRain

    /// One picker section each for temperature, pressure, wind speed and rainfall.
    var body: some View {
        List {
            // Each Picker keeps its title (VoiceOver still needs one) but
            // hides it visually via .labelsHidden() — .inline style repeats
            // the title as its own in-section row, which duplicated the
            // Section header above it before this.
            Section("Temperature") {
                Picker("Temperature", selection: $temperatureUnit) {
                    ForEach(TemperatureUnit.allCasesSortedByLabel) { unit in
                        Text(unit.label).tag(unit)
                    }
                }
                .pickerStyle(.inline)
                .labelsHidden()
            }
            Section("Pressure") {
                Picker("Pressure", selection: $pressureUnit) {
                    ForEach(PressureUnit.allCasesSortedByLabel) { unit in
                        Text(unit.label).tag(unit)
                    }
                }
                .pickerStyle(.inline)
                .labelsHidden()
            }
            Section("Wind Speed") {
                Picker("Wind Speed", selection: $speedUnit) {
                    ForEach(SpeedUnit.allCasesSortedByLabel) { unit in
                        Text(unit.label).tag(unit)
                    }
                }
                .pickerStyle(.inline)
                .labelsHidden()
            }
            Section {
                Picker("Rainfall", selection: $rainUnit) {
                    ForEach(RainUnit.allCases) { unit in
                        Text(unit.label).tag(unit)
                    }
                }
                .pickerStyle(.inline)
                .labelsHidden()
            } header: {
                Text("Rainfall")
            } footer: {
                SmootNote()
            }
        }
        .navigationTitle("Units")
        .navigationBarTitleDisplayMode(.inline)
    }
}

/// The Settings screen's "Forecast Source" page — pick Automatic (NWS, then
/// Open-Meteo) or one specific Open-Meteo weather model for the Forecast and
/// Local Forecast screens. Weather alerts always come from NWS regardless.
struct ForecastSourceSettingsView: View {
    /// The stored choice — see ForecastModel.swift. Unknown values read as Automatic.
    @AppStorage(ForecastModel.storageKey) private var forecastModelRaw = ForecastModel.defaultStorageValue

    /// The forecast source picker.
    var body: some View {
        List {
            Section {
                // Bound through fromStorage so an unrecognised stored value shows Automatic selected, matching how forecasts behave.
                Picker("Forecast Source", selection: Binding(
                    get: { ForecastModel.fromStorage(forecastModelRaw) },
                    set: { forecastModelRaw = $0.storageValue }
                )) {
                    ForEach(ForecastModel.allCases) { model in
                        Text(model.displayName).tag(model)
                    }
                }
                .pickerStyle(.inline)
                .labelsHidden()
            } footer: {
                Text("Choosing a specific model skips the National Weather Service for forecasts. Weather alerts still come from the National Weather Service.")
            }
        }
        .navigationTitle("Forecast Source")
        .navigationBarTitleDisplayMode(.inline)
    }
}

/// The Settings screen's "Wind Arrows" page — whether the Wind Direction
/// chart's arrows (and its compass needle) point to where the wind is coming
/// from (the default, and the weather convention) or where it is going.
struct WindArrowsSettingsView: View {
    /// The stored choice — see WindArrows.swift. Unknown values read as "from".
    @AppStorage(WindArrowConvention.storageKey) private var conventionRaw = WindArrowConvention.defaultStorageValue

    /// The arrow direction picker.
    var body: some View {
        List {
            Section {
                Picker("Wind Arrows", selection: Binding(
                    get: { WindArrowConvention.fromStorage(conventionRaw) },
                    set: { conventionRaw = $0.storageValue }
                )) {
                    Text("Where the wind is coming from").tag(WindArrowConvention.from)
                    Text("Where the wind is going").tag(WindArrowConvention.to)
                }
                .pickerStyle(.inline)
                .labelsHidden()
            } footer: {
                Text("Sets which way the arrows point on the Wind Direction chart. Coming from is the weather convention: a north wind points up.")
            }
        }
        .navigationTitle("Wind Arrows")
        .navigationBarTitleDisplayMode(.inline)
    }
}

/// The Settings screen's "Tile Order" page — the dashboard's tiles as a
/// list to drag into a new order, saved immediately (see TileOrder.swift)
/// so the dashboard behind this sheet rearranges as you go, plus "Reset to
/// Default Order".
struct TileOrderSettingsView: View {
    /// The dashboard's tiles in their current order, as DashboardView
    /// passed them in; seeds `items`.
    let tiles: [TileOrderItem]

    /// The saved custom order (see TileOrder.swift); "" = default order.
    @AppStorage(TileOrder.storageKey) private var tileOrderStorage = ""
    /// The tiles switched off (see TileOrder.swift); "" = all shown.
    @AppStorage(TileOrder.hiddenStorageKey) private var hiddenTilesStorage = ""
    /// The rows as currently arranged on this page.
    @State private var items: [TileOrderItem] = []

    /// The reorderable list of tiles with switches and a reset button.
    var body: some View {
        List {
            if items.isEmpty {
                Text("The dashboard's tiles will appear here once its readings have loaded.")
                    .foregroundStyle(.secondary)
            } else {
                Section {
                    ForEach(items) { item in
                        Toggle(isOn: shownBinding(for: item.id)) {
                            Label(item.label, systemImage: item.systemImage)
                        }
                    }
                    .onMove(perform: move)
                } footer: {
                    Text("Drag the tiles into the order you want on the dashboard. Switch a tile off to hide it.")
                }
                Section {
                    Button("Reset to Default", action: resetToDefault)
                        .disabled(tileOrderStorage.isEmpty && hiddenTilesStorage.isEmpty)
                } footer: {
                    Text("Restores the default order and shows every tile.")
                }
            }
        }
        // Always in edit mode, so every row shows its drag handle
        // without an extra "Edit" tap.
        .environment(\.editMode, .constant(.active))
        .navigationTitle("Tile Order")
        .navigationBarTitleDisplayMode(.inline)
        .onAppear { items = tiles }
    }

    /// Moves rows on this page and saves the new order.
    ///
    /// - Parameters:
    ///   - source: Offsets of the rows being moved.
    ///   - destination: Offset they move to, as `Array.move` expects.
    private func move(from source: IndexSet, to destination: Int) {
        items.move(fromOffsets: source, toOffset: destination)
        let saved = TileOrder.saving(displayed: items.map(\.id), previouslySaved: TileOrder.decode(tileOrderStorage))
        tileOrderStorage = TileOrder.encode(saved)
    }

    /// A binding for one row's switch: on = the tile is shown. Writing it
    /// saves the hidden list at once, so the dashboard updates as you go.
    ///
    /// - Parameter id: The row's tile ID.
    /// - Returns: The binding.
    private func shownBinding(for id: String) -> Binding<Bool> {
        Binding(
            get: { !TileOrder.decode(hiddenTilesStorage).contains(id) },
            set: { shown in
                let updated = TileOrder.settingHidden(id, hidden: !shown, in: TileOrder.decode(hiddenTilesStorage))
                hiddenTilesStorage = TileOrder.encode(updated)
            }
        )
    }

    /// Clears the custom order and the hidden list, putting the rows back in
    /// the default order with every tile shown.
    private func resetToDefault() {
        hiddenTilesStorage = ""
        tileOrderStorage = ""
        let defaultOrder = TileOrder.ordered(items.map(\.id), saved: [])
        items.sort { defaultOrder.firstIndex(of: $0.id)! < defaultOrder.firstIndex(of: $1.id)! }
    }
}

#Preview {
    SettingsView(showingResetConfirmation: .constant(false), tiles: [
        TileOrderItem(id: "4097", label: "Temperature", systemImage: "thermometer"),
        TileOrderItem(id: TileOrder.airQualityTileID, label: "Air Quality", systemImage: "aqi.medium"),
    ])
}

/// The note under the rainfall picker. A picker's rows can't hold links, so
/// "smoot" is linked here instead.
private struct SmootNote: View {
    /// The linked smoot definition.
    var body: some View {
        Text((try? AttributedString(markdown: "1 [smoot](https://en.wiktionary.org/wiki/smoot) = 1.7018 m")) ?? "1 smoot = 1.7018 m")
    }
}
