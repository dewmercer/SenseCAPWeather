// android/app/src/test/java/org/davemercer/sensecapweather/models/AstronomyTest.kt
//
// Purpose:
//   Tests for the Sun and Moon calculations against published times.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.models

import org.davemercer.sensecapweather.R
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import java.time.Instant
import java.time.ZoneId
import java.time.ZoneOffset
import java.time.ZonedDateTime
import kotlin.math.abs

/** Port of ios/SenseCAP_WeatherTests/Models/AstronomyTests.swift (USNO times, 2024 published phases). */
class AstronomyTest {
    /** Seattle's time zone. */
    private val seattle = ZoneId.of("America/Los_Angeles")
    /**
     * Noon on a date in a zone.
     * @param y year.
     * @param m month 1…12.
     * @param d day of month.
     * @param zone time zone.
     * @return the instant.
     */
    private fun noon(y: Int, m: Int, d: Int, zone: ZoneId) = ZonedDateTime.of(y, m, d, 12, 0, 0, 0, zone).toInstant()
    /**
     * Minutes after local midnight.
     * @param time a non-null instant.
     * @param zone time zone.
     * @return 0…1439.
     * @throws NullPointerException if [time] is null.
     */
    private fun minutes(time: Instant?, zone: ZoneId) = time!!.atZone(zone).let { it.hour * 60 + it.minute }

    /** Solstice sunrise and sunset are within 3 minutes of the published times. */
    @Test fun seattleSummerSolstice() {
        val s = Astronomy.summary(47.6062, -122.3321, noon(2026, 6, 21, seattle), seattle)
        assertEquals(5.0 * 60 + 11, minutes(s.sun.rise, seattle).toDouble(), 3.0)
        assertEquals(21.0 * 60 + 11, minutes(s.sun.set, seattle).toDouble(), 3.0)
    }

    /** Polar day and night set the all-day flags and day length. */
    @Test fun polarDayAndNight() {
        val summer = Astronomy.summary(78.2, 15.6, noon(2026, 6, 21, ZoneOffset.UTC), ZoneOffset.UTC)
        assertTrue(summer.sun.upAllDay)
        assertEquals(86400L, summer.dayLengthSeconds)
        val winter = Astronomy.summary(78.2, 15.6, noon(2026, 12, 21, ZoneOffset.UTC), ZoneOffset.UTC)
        assertTrue(winter.sun.downAllDay)
        assertEquals(0L, winter.dayLengthSeconds)
    }

    /** Known full and new moons are named, and the next full moon is found. */
    @Test fun phases() {
        val full = Astronomy.moonPhase(Instant.ofEpochSecond(1713916140))
        assertEquals(R.string.phase_full_moon, full.nameRes)
        assertTrue(full.illumination > 0.99)
        val new = Astronomy.moonPhase(Instant.ofEpochSecond(1712600460))
        assertEquals(R.string.phase_new_moon, new.nameRes)
        assertTrue(new.illumination < 0.01)
        val next = Astronomy.nextPhase(Instant.ofEpochSecond(1712707200), 180.0)
        assertEquals(1713916140.0, next.epochSecond.toDouble(), 3600.0)
    }

    /** A full moon rises near sunset. */
    @Test fun fullMoonRisesAtSunset() {
        val s = Astronomy.summary(47.6062, -122.3321, noon(2024, 4, 23, seattle), seattle)
        assertTrue(abs(s.moon.rise!!.epochSecond - s.sun.set!!.epochSecond) < 3600)
    }
}
