// android/app/src/test/java/org/davemercer/sensecapweather/models/WindArrowsTest.kt
//
// Purpose:
//   Tests for WindArrows.kt: the arrow-direction setting, circular averaging, speed bands, and bucketing
//   a series into arrows.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.models

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import java.time.Instant

/** Tests for the Wind Direction chart's pure logic. */
class WindArrowsTest {
    /** A fixed start so bucket maths is deterministic. */
    private val start = Instant.ofEpochSecond(1_800_000_000)

    /**
     * Builds a history point [minutes] after [start].
     * @param minutes offset.
     * @param value the reading.
     * @return the point.
     */
    private fun point(minutes: Long, value: Double) = HistoryPoint(start.plusSeconds(minutes * 60), value)

    /**
     * Distance of a bearing from north, in degrees.
     * @param degrees bearing 0…360.
     * @return 0…180.
     */
    private fun fromNorth(degrees: Double) = minOf(degrees, 360 - degrees)

    /** Unknown stored values read as "from" (the default). */
    @Test fun unknownStoredValueIsFrom() {
        assertEquals(WindArrowConvention.FROM, WindArrowConvention.fromStorage(null))
        assertEquals(WindArrowConvention.FROM, WindArrowConvention.fromStorage("sideways"))
        assertEquals(WindArrowConvention.TO, WindArrowConvention.fromStorage("to"))
        assertEquals("windArrowConvention", WindArrowConvention.STORAGE_KEY)
    }

    /** "From" points at the reported bearing; "to" points the opposite way, wrapping past 360. */
    @Test fun rotation() {
        assertEquals(90.0, WindArrowConvention.FROM.rotation(90.0), 1e-9)
        assertEquals(270.0, WindArrowConvention.TO.rotation(90.0), 1e-9)
        assertEquals(90.0, WindArrowConvention.TO.rotation(270.0), 1e-9)
        assertEquals(0.0, WindArrowConvention.FROM.rotation(360.0), 1e-9)
        assertEquals(350.0, WindArrowConvention.FROM.rotation(-10.0), 1e-9)
    }

    /** Bearings either side of north average to north, not south. */
    @Test fun circularMeanAcrossNorth() {
        assertEquals(0.0, fromNorth(WindArrows.circularMean(listOf(350.0, 10.0))!!), 1e-6)
        assertEquals(90.0, WindArrows.circularMean(listOf(80.0, 100.0))!!, 1e-6)
    }

    /** No bearings, or exactly opposite ones, have no mean. */
    @Test fun circularMeanUndefined() {
        assertNull(WindArrows.circularMean(emptyList()))
        assertNull(WindArrows.circularMean(listOf(0.0, 180.0)))
    }

    /** The needle grows with speed, is clamped at both ends, and has a mid-size fallback for unknown speed. */
    @Test fun needleScale() {
        assertEquals(0.6, WindArrows.needleScale(0.0), 1e-9)
        assertEquals(0.6, WindArrows.needleScale(-4.0), 1e-9)
        assertEquals(0.8, WindArrows.needleScale(4.0), 1e-9)
        assertEquals(1.0, WindArrows.needleScale(8.0), 1e-9)
        assertEquals(1.0, WindArrows.needleScale(40.0), 1e-9)
        assertEquals(0.8, WindArrows.needleScale(null), 1e-9)
    }

    /** Speeds land in the band their edges define. */
    @Test fun speedBands() {
        assertEquals(0, WindArrows.speedBand(0.0))
        assertEquals(1, WindArrows.speedBand(1.5))
        assertEquals(1, WindArrows.speedBand(5.4))
        assertEquals(2, WindArrows.speedBand(5.5))
        assertEquals(3, WindArrows.speedBand(30.0))
    }

    /** Readings collapse into one arrow per occupied bucket, with the bucket's mean speed. */
    @Test fun arrowsBucketing() {
        val arrows = WindArrows.arrows(
            listOf(point(5, 350.0), point(10, 10.0), point(40, 180.0)),
            listOf(point(5, 2.0), point(10, 4.0), point(40, 8.0)),
            start, start.plusSeconds(3600), 2,
        )
        assertEquals(2, arrows.size)
        assertEquals(0.0, fromNorth(arrows[0].degrees), 1e-6)
        assertEquals(3.0, arrows[0].speedMPS!!, 1e-9)
        assertEquals(180.0, arrows[1].degrees, 1e-6)
        assertEquals(start.plusSeconds(15 * 60), arrows[0].date)
    }

    /** Empty buckets make no arrow, readings outside the window are ignored, and missing speeds give null. */
    @Test fun arrowsSkipEmptyAndOutOfWindow() {
        val arrows = WindArrows.arrows(listOf(point(5, 90.0), point(-30, 270.0), point(120, 270.0)), emptyList(), start, start.plusSeconds(3600), 4)
        assertEquals(1, arrows.size)
        assertNull(arrows[0].speedMPS)
        assertTrue(WindArrows.arrows(emptyList(), emptyList(), start, start.plusSeconds(3600), 4).isEmpty())
    }

    /** A reading exactly at the window's end belongs to the last bucket, not past it. */
    @Test fun arrowsIncludeWindowEnd() {
        val arrows = WindArrows.arrows(listOf(point(60, 45.0)), emptyList(), start, start.plusSeconds(3600), 4)
        assertEquals(listOf(3), arrows.map { it.id })
    }

    /** Nearest-in-time lookup picks the closer neighbour and tolerates an empty list. */
    @Test fun nearest() {
        val points = listOf(point(0, 1.0), point(10, 2.0), point(20, 3.0))
        assertEquals(2.0, WindArrows.nearest(points, start.plusSeconds(9 * 60))!!.value, 0.0)
        assertNull(WindArrows.nearest(emptyList(), start))
        assertNotNull(WindArrows.nearest(points, start))
    }
}
