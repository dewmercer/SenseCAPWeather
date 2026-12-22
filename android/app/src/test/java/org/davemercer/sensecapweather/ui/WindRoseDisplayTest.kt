// android/app/src/test/java/org/davemercer/sensecapweather/ui/WindRoseDisplayTest.kt
//
// Purpose:
//   Tests for which state the wind rose card shows.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.ui

import org.davemercer.sensecapweather.models.HistoryRange
import org.davemercer.sensecapweather.models.WindRose
import org.junit.Assert.assertEquals
import org.junit.Test

/** Port of ios/SenseCAP_WeatherTests/Views/WindRoseCardDisplayTests.swift. */
class WindRoseDisplayTest {
    /** A rose with no samples. */
    private val emptyRose = WindRose.from(emptyList(), emptyList())
    /** A rose with one sample. */
    private val oneSampleRose = WindRose.fromPairs(listOf(90.0 to 3.0))
    /**
     * Calls WindRoseDisplay.of with defaults.
     * @param shown the rose, or null.
     * @param range selected range.
     * @param loading whether loading.
     * @param failed whether the range failed.
     * @param dayFailed whether the day fetch failed.
     * @return the display state.
     */
    private fun display(shown: WindRose?, range: HistoryRange = HistoryRange.DAY, loading: Boolean = false, failed: Boolean = false, dayFailed: Boolean = false) =
        WindRoseDisplay.of(shown, range, loading, failed, dayFailed)

    /** An empty day shows "no readings". */
    @Test fun emptyDayShowsNoReadings() = assertEquals(WindRoseDisplay.EMPTY, display(emptyRose))
    /** A day not yet loaded shows loading. */
    @Test fun dayNotYetLoadedSpins() = assertEquals(WindRoseDisplay.LOADING, display(null))
    /** A failed day shows failure. */
    @Test fun dayFailedShowsFailure() = assertEquals(WindRoseDisplay.FAILED, display(null, dayFailed = true))
    /** A rose with samples shows the chart. */
    @Test fun roseWithSamplesShowsChart() {
        assertEquals(WindRoseDisplay.CHART, display(oneSampleRose))
        assertEquals(WindRoseDisplay.CHART, display(oneSampleRose, HistoryRange.WEEK, loading = true))
    }
    /** Longer ranges show loading, failure or empty. */
    @Test fun longerRanges() {
        assertEquals(WindRoseDisplay.LOADING, display(null, HistoryRange.WEEK, loading = true))
        assertEquals(WindRoseDisplay.FAILED, display(null, HistoryRange.MONTH, failed = true))
        assertEquals(WindRoseDisplay.EMPTY, display(emptyRose, HistoryRange.WEEK))
    }
    /** A day failure doesn't affect longer ranges. */
    @Test fun dayFailedIgnoredForLongerRanges() = assertEquals(WindRoseDisplay.EMPTY, display(emptyRose, HistoryRange.WEEK, dayFailed = true))
}
