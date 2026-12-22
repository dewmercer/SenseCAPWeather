// android/app/src/test/java/org/davemercer/sensecapweather/widget/WidgetEntryTest.kt
//
// Purpose:
//   Tests for WidgetEntry's text, JSON round trip and failure handling.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.widget

import org.davemercer.sensecapweather.formatting.PressureUnit
import org.davemercer.sensecapweather.formatting.SpeedUnit
import org.davemercer.sensecapweather.formatting.TemperatureUnit
import org.davemercer.sensecapweather.formatting.UnitPreferences
import org.davemercer.sensecapweather.models.Reading
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test
import java.time.Instant

/** The widget's text (WeatherEntry's display/shortTemperature/wind in WeatherWidget.swift). */
class WidgetEntryTest {
    /** Metric units used by the tests. */
    private val metric = UnitPreferences(TemperatureUnit.CELSIUS, PressureUnit.HPA, SpeedUnit.KPH)
    /** An entry with temperature, wind and pressure. */
    private val entry = WidgetEntry(values = mapOf("4097" to 18.4, "4105" to 3.1, "4104" to 225.0, "4101" to 101420.0), readingTime = null, units = metric)

    /** The short temperature is whole degrees. */
    @Test fun shortTemperatureRoundsToWholeDegrees() = assertEquals("18°", entry.shortTemperature)

    /** Wind is compass point then whole speed. */
    @Test fun windIsCompassPointThenWholeSpeed() = assertEquals("SW 11 km/h", entry.wind { it })

    /** Without a direction only the speed shows. */
    @Test fun windWithoutDirectionIsJustSpeed() =
        assertEquals("11 km/h", entry.copy(values = mapOf("4105" to 3.1)).wind { it })

    /** Missing values show a dash. */
    @Test fun missingValuesAreDashes() {
        val empty = WidgetEntry(emptyMap(), null, metric)
        assertEquals("—", empty.shortTemperature)
        assertEquals("—", empty.wind { it })
        assertEquals("—", empty.display("4097"))
    }

    /** Display uses the chosen units. */
    @Test fun displayUsesTheChosenUnits() = assertEquals("1014.2 hPa", entry.display("4101"))

    /** An entry survives JSON. */
    @Test fun roundTripsThroughJson() = assertEquals(entry, WidgetEntry.fromJson(entry.toJson()))

    /** Values and the newest time come from the readings. */
    @Test fun fromReadingsTakesValuesAndTheNewestTime() {
        val e = WidgetEntry.fromReadings(listOf(
            Reading("4097", "℃", 18.4, Instant.ofEpochSecond(100)),
            Reading("4098", "%RH", 60.0, Instant.ofEpochSecond(200)),
        ), metric)
        assertEquals(mapOf("4097" to 18.4, "4098" to 60.0), e.values)
        assertEquals(Instant.ofEpochSecond(200), e.readingTime)
        assertNull(e.problem)
    }

    /** A failure keeps the last readings. */
    @Test fun afterFailureKeepsTheLastReadingsMarkedUnreachable() {
        val previous = entry.copy(readingTime = Instant.ofEpochSecond(100))
        val e = WidgetEntry.afterFailure(previous, metric)
        assertEquals(previous.values, e.values)
        assertEquals(previous.readingTime, e.readingTime)
        assertEquals(WidgetEntry.Problem.UNREACHABLE, e.problem)
    }

    /** A failure with nothing cached is unreachable. */
    @Test fun afterFailureWithNothingCachedIsJustUnreachable() {
        assertEquals(WidgetEntry(emptyMap(), null, metric, WidgetEntry.Problem.UNREACHABLE), WidgetEntry.afterFailure(null, metric))
        val setUp = WidgetEntry(emptyMap(), null, metric, WidgetEntry.Problem.NOT_SET_UP)
        assertEquals(WidgetEntry.Problem.UNREACHABLE, WidgetEntry.afterFailure(setUp, metric).problem)
    }
}
