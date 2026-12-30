// ios/SenseCAP_Weather/Networking/WiFiNetworkList.swift
//
// Purpose:
//   The Wi-Fi networks offered while pairing a display: tidying what the display found, and what stays
//   chosen after another search.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import Foundation

/// One access point a display found.
struct FoundAccessPoint: Sendable {
    /// The network's name; empty if it's hidden.
    let name: String
    /// Signal strength in dBm, normally -100 (weakest) to 0.
    let signal: Int
}

/// Turns what a display found into the list to choose from.
enum WiFiNetworkList {
    /// The networks' names, strongest first, each listed once. Hidden networks are left out.
    /// - Parameter found: Every access point found, in any order.
    /// - Returns: The names; empty if there are none.
    static func names(from found: [FoundAccessPoint]) -> [String] {
        var strongest: [String: Int] = [:]
        for point in found where !point.name.trimmingCharacters(in: .whitespaces.union(.init(charactersIn: "\0"))).isEmpty {
            strongest[point.name] = max(point.signal, strongest[point.name] ?? Int.min)
        }
        return strongest.sorted { ($1.value, $0.key) < ($0.value, $1.key) }.map(\.key)
    }
}

/// What's chosen in the list of networks.
enum WiFiNetworkChoice: Hashable {
    /// Nothing yet.
    case undecided
    /// A network the display found, by name.
    case listed(String)
    /// A name the user types.
    case other

    /// What stays chosen after a search.
    /// - Parameter names: The networks it found; empty if it failed.
    /// - Returns: Typing a name if there's nothing to choose from, and no choice if the chosen network
    ///   is no longer there.
    func afterSearch(finding names: [String]) -> WiFiNetworkChoice {
        if names.isEmpty { return .other }
        if case .listed(let name) = self, !names.contains(name) { return .undecided }
        return self
    }

    /// The network to join.
    /// - Parameter typed: The name in the text field.
    /// - Returns: Its name; empty if there isn't one yet.
    func ssid(typed: String) -> String {
        switch self {
        case .undecided: ""
        case .listed(let name): name
        case .other: typed
        }
    }
}
