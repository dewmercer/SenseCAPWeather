// android/app/src/test/java/org/davemercer/sensecapweather/models/TrendTest.kt
//
// Purpose:
//   Tests for the 3-hour trends.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.models

import org.davemercer.sensecapweather.formatting.PressureUnit
import org.davemercer.sensecapweather.formatting.SpeedUnit
import org.davemercer.sensecapweather.formatting.TemperatureUnit
import org.davemercer.sensecapweather.formatting.UnitPreferences
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test
import java.time.Instant

/** Port of ios/SenseCAP_WeatherTests/Models/TrendTests.swift. */
class TrendTest {
    /** The series' first time. */
    private val t0: Instant = Instant.ofEpochSecond(1_800_000_000)
    /**
     * A half-hourly series.
     * @param hours length.
     * @param value value at each index.
     * @return the points.
     */
    private fun series(hours: Int, value: (Int) -> Double) =
        (0..hours * 2).map { HistoryPoint(t0.plusSeconds(it * 1800L), value(it)) }

    /** The reading 3 hours back is used. */
    @Test fun trendUsesReadingThreeHoursBeforeNewest() =
        assertEquals(ValueTrend(6.0, 12.0), Trend.trend(series(6) { it.toDouble() }))

    /** No trend without enough history. */
    @Test fun noTrendWithoutEnoughHistory() {
        assertNull(Trend.trend(series(2) { it.toDouble() }))
        assertNull(Trend.trend(emptyList()))
    }

    /** The older reading must be within 45 minutes of the mark. */
    @Test fun toleranceAroundThreeHourMark() {
        val newest = HistoryPoint(t0.plusSeconds(4 * 3600), 10.0)
        val near = HistoryPoint(t0.plusSeconds(4 * 3600 - 3 * 3600 - 40 * 60), 7.0)
        assertEquals(ValueTrend(7.0, 10.0), Trend.trend(listOf(near, newest)))
        val far = HistoryPoint(t0.plusSeconds(4 * 3600 - 3 * 3600 - 50 * 60), 7.0)
        assertNull(Trend.trend(listOf(far, newest)))
    }

    /** Small changes count as steady. */
    @Test fun directionUsesSteadyThresholds() {
        assertEquals(TrendDirection.STEADY, Trend.direction(ValueTrend(101_000.0, 101_050.0), "4101"))
        assertEquals(TrendDirection.RISING, Trend.direction(ValueTrend(101_000.0, 101_200.0), "4101"))
        assertEquals(TrendDirection.FALLING, Trend.direction(ValueTrend(20.0, 19.2), "4097"))
        assertEquals(TrendDirection.STEADY, Trend.direction(ValueTrend(20.0, 20.3), "4097"))
        assertEquals(TrendDirection.STEADY, Trend.direction(ValueTrend(50.0, 52.0), "4098"))
        assertEquals(TrendDirection.RISING, Trend.direction(ValueTrend(50.0, 53.0), "4098"))
    }

    /** The UI wraps this in the translated "%1$s in 3h". */
    @Test fun changeStringConvertsUnits() {
        val prefs = UnitPreferences(TemperatureUnit.FAHRENHEIT, PressureUnit.HPA, SpeedUnit.METERS_PER_SECOND)
        assertEquals("+1.2 hPa", Trend.changeString(ValueTrend(101_000.0, 101_120.0), "4101", "Pa", prefs))
        assertEquals("−3.6 °F", Trend.changeString(ValueTrend(20.0, 18.0), "4097", "°C", prefs))
        val inHg = UnitPreferences(TemperatureUnit.CELSIUS, PressureUnit.IN_HG, SpeedUnit.METERS_PER_SECOND)
        assertEquals("0.00 inHg", Trend.changeString(ValueTrend(101_325.0, 101_325.0), "4101", "Pa", inHg))
    }
}
