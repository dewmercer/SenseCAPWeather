// android/app/src/test/java/org/davemercer/sensecapweather/models/ReadingTest.kt
//
// Purpose:
//   Tests for HistoryRange and ValueRange.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.models

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

/** Port of ios/SenseCAP_WeatherTests/Models/ReadingTests.swift (HistoryRangeTests) plus ValueRange. */
class ReadingTest {
    /** Each range's span. */
    @Test fun spanSeconds() {
        assertEquals(24L * 3600, HistoryRange.DAY.spanSeconds)
        assertEquals(7L * 24 * 3600, HistoryRange.WEEK.spanSeconds)
        assertEquals(30L * 24 * 3600, HistoryRange.MONTH.spanSeconds)
    }

    /** Each range's reading limit. */
    @Test fun limits() {
        assertEquals(600, HistoryRange.DAY.limit)
        assertEquals(3000, HistoryRange.WEEK.limit)
        assertEquals(6000, HistoryRange.MONTH.limit)
    }

    /** Stored strings match iOS. */
    @Test fun storageValuesMatchIOSRawValues() =
        assertEquals(listOf("24h", "7d", "30d"), HistoryRange.entries.map { it.storageValue })

    /** The range of values, or null when there are none. */
    @Test fun valueRangeOfValues() {
        assertEquals(ValueRange(-2.0, 7.5), ValueRange.of(listOf(3.0, -2.0, 7.5)))
        assertNull(ValueRange.of(emptyList()))
    }
}
