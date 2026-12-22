// android/app/src/test/java/org/davemercer/sensecapweather/models/DevicePositionTest.kt
//
// Purpose:
//   Tests for the DevicePosition and DeviceInfo data classes.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.models

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

/** Port of ios/SenseCAP_WeatherTests/Models/DevicePositionTests.swift. */
class DevicePositionTest {
    /** Coordinates are stored. */
    @Test fun storesLatitudeAndLongitude() {
        val position = DevicePosition(47.6, -122.3)
        assertEquals(47.6, position.latitude, 0.0)
        assertEquals(-122.3, position.longitude, 0.0)
    }

    /** The name may be null. */
    @Test fun deviceInfoNameCanBeNull() = assertNull(DeviceInfo(DevicePosition(1.0, 2.0), null).name)
    /** The name is stored. */
    @Test fun deviceInfoCarriesName() = assertEquals("Backyard", DeviceInfo(DevicePosition(1.0, 2.0), "Backyard").name)
}
