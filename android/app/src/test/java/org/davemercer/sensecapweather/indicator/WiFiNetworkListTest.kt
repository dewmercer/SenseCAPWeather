// android/app/src/test/java/org/davemercer/sensecapweather/indicator/WiFiNetworkListTest.kt
//
// Purpose:
//   Tests for the list of Wi-Fi networks offered while pairing a display.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.indicator

import org.junit.Assert.assertEquals
import org.junit.Test

/** Tests [WiFiNetworkList] and [WiFiNetworkChoice]. */
class WiFiNetworkListTest {
    /** Strongest first, one entry per name (at its strongest), and no hidden networks. */
    @Test fun names() {
        val found = listOf(
            FoundAccessPoint("Cafe", -80), FoundAccessPoint("Home", -70), FoundAccessPoint("", -20),
            FoundAccessPoint("\u0000\u0000", -20), FoundAccessPoint("Home", -40), FoundAccessPoint("Attic", -80),
        )
        assertEquals(listOf("Home", "Attic", "Cafe"), WiFiNetworkList.names(found))
        assertEquals(emptyList<String>(), WiFiNetworkList.names(emptyList()))
    }

    /** Another search keeps the choice if it can. */
    @Test fun choiceAfterSearch() {
        val home = WiFiNetworkChoice.Listed("Home")
        assertEquals(WiFiNetworkChoice.Undecided, WiFiNetworkChoice.Undecided.afterSearch(listOf("Home")))
        assertEquals(home, home.afterSearch(listOf("Cafe", "Home")))
        assertEquals(WiFiNetworkChoice.Undecided, home.afterSearch(listOf("Cafe")))
        assertEquals(WiFiNetworkChoice.Other, WiFiNetworkChoice.Other.afterSearch(listOf("Home")))
        assertEquals(WiFiNetworkChoice.Other, WiFiNetworkChoice.Undecided.afterSearch(emptyList()))
    }

    /** Only a typed name comes from the text field. */
    @Test fun ssid() {
        assertEquals("", WiFiNetworkChoice.Undecided.ssid("Typed"))
        assertEquals("Home", WiFiNetworkChoice.Listed("Home").ssid("Typed"))
        assertEquals("Typed", WiFiNetworkChoice.Other.ssid("Typed"))
    }
}
