// android/app/src/test/java/org/davemercer/sensecapweather/models/RainAccumulationTest.kt
//
// Purpose:
//   Tests for the rolling rain totals.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.models

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import java.time.Instant

/** Port of ios/SenseCAP_WeatherTests/Models/RainAccumulationTests.swift. */
class RainAccumulationTest {
    /** The series' first time. */
    private val start: Instant = Instant.ofEpochSecond(0)
    /**
     * A time after [start].
     * @param hours offset.
     * @return the instant.
     */
    private fun at(hours: Long): Instant = start.plusSeconds(hours * 3600)
    /**
     * An hourly series from [start].
     * @param values one per hour.
     * @return the points.
     */
    private fun series(values: List<Double>) = values.mapIndexed { i, v -> HistoryPoint(at(i.toLong()), v) }
    /**
     * A series used by several tests.
     * @return the points.
     */
    private fun exampleSeries() = series(listOf(1.0, 3.0, 3.0, 5.0, 10.0, 10.0, 10.0, 10.0, 11.0, 11.0))

    /** Increases are summed. */
    @Test fun sumsPositiveDeltas() = assertEquals(5.0, RainAccumulation.rollingTotal(listOf(100.0, 102.5, 105.0)), 0.0)
    /** Unchanged values add nothing. */
    @Test fun unchangedValuesAddNothing() = assertEquals(0.0, RainAccumulation.rollingTotal(listOf(50.0, 50.0)), 0.0)
    /** A drop counts the new value as rain. */
    @Test fun dropIsTreatedAsStationResetNotNegativeDelta() = assertEquals(23.0, RainAccumulation.rollingTotal(listOf(100.0, 120.0, 3.0)), 0.0)

    /** Fewer than two readings total zero. */
    @Test fun fewerThanTwoPointsReturnsZero() {
        assertEquals(0.0, RainAccumulation.rollingTotal(emptyList()), 0.0)
        assertEquals(0.0, RainAccumulation.rollingTotal(listOf(42.0)), 0.0)
    }

    /** Each point totals its own trailing window. */
    @Test fun eachPointIsItsOwnTrailingWindowTotal() {
        val totals = RainAccumulation.trailingTotals(exampleSeries(), 3 * 3600, at(3))
        assertEquals(listOf(4.0, 7.0, 7.0, 5.0, 0.0, 1.0, 1.0), totals.map { it.value })
    }

    /** Lead-in points are used but not returned. */
    @Test fun leadInPointsAreUsedButNotReturned() {
        val totals = RainAccumulation.trailingTotals(exampleSeries(), 3 * 3600, at(8))
        assertEquals(listOf(at(8), at(9)), totals.map { it.date })
        assertEquals(listOf(1.0, 1.0), totals.map { it.value })
    }

    /** The newest point equals the rolling total. */
    @Test fun trailingTotalsNewestEqualsRollingTotal() {
        val totals = RainAccumulation.trailingTotals(exampleSeries(), 3 * 3600, start)
        assertEquals(RainAccumulation.rollingTotal(listOf(10.0, 11.0, 11.0)), totals.last().value, 0.0)
    }

    /** Early points under-report rather than count the accumulator. */
    @Test fun pointsWithoutAFullWindowUnderReportRatherThanCountingTheAccumulator() {
        val totals = RainAccumulation.trailingTotals(exampleSeries(), 3 * 3600, start)
        assertEquals(listOf(0.0, 2.0, 2.0, 4.0, 7.0, 7.0, 5.0, 0.0, 1.0, 1.0), totals.map { it.value })
    }

    /** A station reset never gives a negative total. */
    @Test fun stationResetInsideAWindowNeverGoesNegative() {
        val totals = RainAccumulation.trailingTotals(series(listOf(100.0, 120.0, 5.0, 6.0)), 2 * 3600, start)
        assertEquals(listOf(0.0, 20.0, 25.0, 6.0), totals.map { it.value })
        assertTrue(totals.all { it.value >= 0 })
    }

    /** No readings give no points. */
    @Test fun emptySeriesReturnsNoPoints() = assertTrue(RainAccumulation.trailingTotals(emptyList(), displayStart = start).isEmpty())

    /** Only readings inside the window count. */
    @Test fun totalCountsOnlyReadingsInsideTheWindow() =
        assertEquals(7.0, RainAccumulation.total(exampleSeries(), at(2), at(5))!!, 0.0)

    /** The whole series matches the rolling total. */
    @Test fun totalOverTheWholeSeriesMatchesRollingTotal() {
        val s = exampleSeries()
        assertEquals(RainAccumulation.rollingTotal(s.map { it.value }), RainAccumulation.total(s, s.first().date, s.last().date)!!, 0.0)
    }

    /** A reset never makes the period total negative. */
    @Test fun totalAcrossAStationResetNeverGoesNegative() =
        assertEquals(23.0, RainAccumulation.total(series(listOf(100.0, 120.0, 3.0)), start, at(2))!!, 0.0)

    /** One reading totals zero; none gives null. */
    @Test fun totalForAWindowWithOneOrNoReadings() {
        val s = exampleSeries()
        assertEquals(0.0, RainAccumulation.total(s, start, start.plusSeconds(60))!!, 0.0)
        assertNull(RainAccumulation.total(s, start.plusSeconds(60), start.plusSeconds(120)))
    }
}
