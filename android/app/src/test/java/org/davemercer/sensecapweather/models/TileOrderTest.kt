// android/app/src/test/java/org/davemercer/sensecapweather/models/TileOrderTest.kt
//
// Purpose:
//   Tests for tile ordering and hidden tiles.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.models

import org.junit.Assert.assertEquals
import org.junit.Test

/** Port of ios/SenseCAP_WeatherTests/Models/TileOrderTests.swift. */
class TileOrderTest {
    /** Stored order round-trips and empty entries drop. */
    @Test fun encodeDecodeRoundTrip() {
        val ids = listOf("4105", "air_quality", "4097")
        assertEquals(ids, TileOrder.decode(TileOrder.encode(ids)))
        assertEquals(emptyList<String>(), TileOrder.decode(""))
        assertEquals(listOf("4097", "4105"), TileOrder.decode("4097,,4105"))
    }

    /** With nothing saved the default order applies. */
    @Test fun orderedWithNothingSavedUsesDefaultOrder() =
        assertEquals(listOf("4097", "4113", "4105", "air_quality"), TileOrder.ordered(listOf("air_quality", "4105", "4097", "4113"), emptyList()))

    /** Saved tiles come first. */
    @Test fun orderedFollowsSavedOrderThenDefault() =
        assertEquals(
            listOf("air_quality", "4105", "4097", "4113"),
            TileOrder.ordered(listOf("4097", "4113", "4105", "air_quality"), listOf("air_quality", "9999", "4105")),
        )

    /** Tiles not on screen are kept when saving. */
    @Test fun savingKeepsOffscreenIDs() =
        assertEquals(listOf("4105", "4097", "air_quality"), TileOrder.saving(listOf("4105", "4097"), listOf("4097", "air_quality", "4105")))

    /** Hiding and unhiding edit the list. */
    @Test fun settingHidden() {
        assertEquals(listOf("4105", "4097"), TileOrder.settingHidden("4097", true, listOf("4105")))
        assertEquals(listOf("4097"), TileOrder.settingHidden("4097", true, listOf("4097")))
        assertEquals(listOf("4105"), TileOrder.settingHidden("4097", false, listOf("4097", "4105")))
    }
}
