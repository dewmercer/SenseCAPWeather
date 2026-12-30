// android/app/src/main/java/org/davemercer/sensecapweather/indicator/WiFiNetworkList.kt
//
// Purpose:
//   The Wi-Fi networks offered while pairing a display: tidying what the display found, and what stays chosen after
//   another search. A port of WiFiNetworkList.swift.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.indicator

/**
 * One access point a display found.
 * @property name the network's name; empty if it's hidden.
 * @property signal signal strength in dBm, normally -100 (weakest) to 0.
 */
data class FoundAccessPoint(val name: String, val signal: Int)

/** Turns what a display found into the list to choose from. */
object WiFiNetworkList {
    /**
     * The networks' names, strongest first, each listed once. Hidden networks are left out.
     * @param found every access point found, in any order.
     * @return the names; empty if there are none.
     */
    fun names(found: List<FoundAccessPoint>): List<String> = found
        .filter { point -> point.name.any { !it.isWhitespace() && it != '\u0000' } }
        .groupBy({ it.name }, { it.signal })
        .entries
        .sortedWith(compareByDescending<Map.Entry<String, List<Int>>> { it.value.max() }.thenBy { it.key })
        .map { it.key }
}

/** What's chosen in the list of networks. */
sealed interface WiFiNetworkChoice {
    /** Nothing yet. */
    data object Undecided : WiFiNetworkChoice

    /**
     * A network the display found.
     * @property name its name.
     */
    data class Listed(val name: String) : WiFiNetworkChoice

    /** A name the user types. */
    data object Other : WiFiNetworkChoice

    /**
     * What stays chosen after a search.
     * @param names the networks it found; empty if it failed.
     * @return typing a name if there's nothing to choose from, and no choice if the chosen network is no longer there.
     */
    fun afterSearch(names: List<String>): WiFiNetworkChoice = when {
        names.isEmpty() -> Other
        this is Listed && name !in names -> Undecided
        else -> this
    }

    /**
     * The network to join.
     * @param typed the name in the text field.
     * @return its name; empty if there isn't one yet.
     */
    fun ssid(typed: String): String = when (this) {
        Undecided -> ""
        is Listed -> name
        Other -> typed
    }
}
