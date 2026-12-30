// android/app/src/test/java/org/davemercer/sensecapweather/ui/DashboardStateTest.kt
//
// Purpose:
//   Tests for DashboardState.withoutPosition().
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.ui

import org.davemercer.sensecapweather.models.AirQualityReading
import org.davemercer.sensecapweather.models.DevicePosition
import org.davemercer.sensecapweather.models.NWSAlert
import org.davemercer.sensecapweather.models.NWSAlertSeverity
import org.davemercer.sensecapweather.models.ValueRange
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import java.time.Instant

/** Review Focus #2: a station with no position (or whose device info can't be fetched) shows no position-dependent data. */
class DashboardStateTest {
    /** A state as left by a previous station that had a position, alerts and Air Quality. */
    private val previousStation = DashboardState(
        airQuality = AirQualityReading(42, 10.0, 20.0, Instant.EPOCH),
        airQualityExtremes = ValueRange(10.0, 50.0),
        position = DevicePosition(40.0, -75.0),
        deviceName = "Old Station",
        alerts = listOf(NWSAlert("1", "Flood Warning", "h", NWSAlertSeverity.SEVERE, null, null, "s", "a", "d", "i")),
        alertsError = "x",
    )

    /** Position-dependent values are cleared. */
    @Test
    fun withoutPositionClearsEveryPositionDependentValue() {
        val s = previousStation.withoutPosition()
        assertNull(s.airQuality)
        assertNull(s.airQualityExtremes)
        assertNull(s.position)
        assertNull(s.deviceName)
        assertTrue(s.alerts.isEmpty())
        assertNull(s.alertsError)
    }

    /** The readings error is kept. */
    @Test
    fun withoutPositionKeepsTheReadings() {
        val withError = previousStation.copy(error = "readings failed")
        assertEquals("readings failed", withError.withoutPosition().error)
    }

    /** An air-quality outage keeps the position, so Radar and Sun & Moon stay. */
    @Test
    fun withoutAirQualityKeepsThePosition() {
        val s = previousStation.withoutAirQuality()
        assertNull(s.airQuality)
        assertNull(s.airQualityExtremes)
        assertEquals(DevicePosition(40.0, -75.0), s.position)
        assertEquals("Old Station", s.deviceName)
    }
}
