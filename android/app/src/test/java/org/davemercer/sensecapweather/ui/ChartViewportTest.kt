// android/app/src/test/java/org/davemercer/sensecapweather/ui/ChartViewportTest.kt
//
// Purpose:
//   Tests for ChartViewport, the history chart's zoom and scroll maths.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.ui

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

/** The history chart's zoom/scroll maths (HistoryChartView.swift's setZoom/clampedStart/resetZoom). */
class ChartViewportTest {
    /** A viewport over one day of data, in seconds. */
    private val day = ChartViewport(fullStart = 0.0, fullEnd = 86400.0)

    /** Unzoomed shows all the data. */
    @Test fun unzoomedShowsEverything() {
        assertFalse(day.isZoomed)
        assertEquals(0.0 to 86400.0, day.visible)
    }

    /** Zooming keeps the centre. */
    @Test fun zoomKeepsTheCentre() {
        val zoomed = day.zoomed(43200.0)
        assertTrue(zoomed.isZoomed)
        assertEquals(21600.0 to 64800.0, zoomed.visible)
    }

    /** The span has a 30-minute minimum. */
    @Test fun zoomNeverGoesBelowThirtyMinutes() {
        assertEquals(1800.0, day.zoomed(10.0).visibleSpan, 0.0)
    }

    /** Zooming out fully resets the zoom. */
    @Test fun zoomingOutToTheFullSpanResets() {
        val out = day.zoomed(43200.0).zoomed(200000.0)
        assertFalse(out.isZoomed)
        assertNull(out.zoomSpan)
    }

    /** Scrolling stays within the data. */
    @Test fun scrollIsClampedToTheData() {
        val zoomed = day.zoomed(3600.0)
        assertEquals(0.0, zoomed.scrolledBy(-1e9).visible.first, 0.0)
        assertEquals(86400.0, zoomed.scrolledBy(1e9).visible.second, 0.0)
        assertEquals(zoomed.visible.first + 600, zoomed.scrolledBy(600.0).visible.first, 0.0)
    }

    /** Data shorter than the minimum span can't zoom. */
    @Test fun shortDataCanZoomToItsOwnSpanOnly() {
        val short = ChartViewport(0.0, 600.0)
        assertFalse(short.zoomed(300.0).isZoomed)
    }
}
