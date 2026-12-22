// android/app/src/test/java/org/davemercer/sensecapweather/models/MeasurementInfoTest.kt
//
// Purpose:
//   Tests for the measurement table, its ordering, compass labels and UV tiers.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.models

import org.davemercer.sensecapweather.R
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

/** Port of ios/SenseCAP_WeatherTests/Models/MeasurementInfoTests.swift. */
class MeasurementInfoTest {
    /** A known ID has its label and unit. */
    @Test fun knownMeasurementReturnsItsInfo() {
        val info = MeasurementInfo.info("4097")
        assertEquals(R.string.measurement_temperature, info.labelRes)
        assertEquals("°C", info.unit)
    }

    /** An unknown ID gets the generic label with the ID. */
    @Test fun unknownMeasurementFallsBackToGenericLabel() {
        val info = MeasurementInfo.info("9999")
        assertEquals(R.string.measurement_unknown, info.labelRes)
        assertEquals("9999", info.labelArg)
        assertEquals("", info.unit)
    }

    /** Priority IDs sort first. */
    @Test fun sortKeyOrdersPriorityMeasurementsFirst() =
        assertTrue(MeasurementInfo.sortComparator.compare("4097", "4098") < 0)

    /** Unlisted IDs sort last. */
    @Test fun sortKeyPutsUnlistedMeasurementsLast() =
        assertTrue(MeasurementInfo.sortComparator.compare("4202", "4102") < 0)

    /** Unlisted IDs sort by ID. */
    @Test fun unlistedMeasurementsSortById() =
        assertTrue(MeasurementInfo.sortComparator.compare("4102", "4103") < 0)

    /** 0° is N. */
    @Test fun compassLabelNorth() = assertEquals("N", MeasurementInfo.compassLabel(0.0))
    /** 90° is E. */
    @Test fun compassLabelEast() = assertEquals("E", MeasurementInfo.compassLabel(90.0))

    /** Bearings above 360 wrap. */
    @Test fun compassLabelWrapsAbove360() {
        assertEquals("N", MeasurementInfo.compassLabel(360.0))
        assertEquals("N", MeasurementInfo.compassLabel(370.0))
    }

    /** Negative bearings wrap. */
    @Test fun compassLabelHandlesNegativeDegrees() = assertEquals("W", MeasurementInfo.compassLabel(-90.0))

    /** Under 3 is Low. */
    @Test fun uvRiskLow() {
        assertEquals(UVRisk.LOW, MeasurementInfo.uvRisk(0.0))
        assertEquals(UVRisk.LOW, MeasurementInfo.uvRisk(2.9))
    }

    /** 3 to under 6 is Moderate. */
    @Test fun uvRiskModerate() {
        assertEquals(UVRisk.MODERATE, MeasurementInfo.uvRisk(3.0))
        assertEquals(UVRisk.MODERATE, MeasurementInfo.uvRisk(5.9))
    }

    /** 6 is High. */
    @Test fun uvRiskHigh() = assertEquals(UVRisk.HIGH, MeasurementInfo.uvRisk(6.0))
    /** 8 is Very High. */
    @Test fun uvRiskVeryHigh() = assertEquals(UVRisk.VERY_HIGH, MeasurementInfo.uvRisk(8.0))

    /** 11 and above is Extreme. */
    @Test fun uvRiskExtremeBeyondEleven() {
        assertEquals(UVRisk.EXTREME, MeasurementInfo.uvRisk(11.0))
        assertEquals(UVRisk.EXTREME, MeasurementInfo.uvRisk(20.0))
    }

    /** Each UV tier has its severity. */
    @Test fun uvRiskSeverityMapping() {
        assertEquals(Severity.GOOD, UVRisk.LOW.severity)
        assertEquals(Severity.WARNING, UVRisk.MODERATE.severity)
        assertEquals(Severity.SERIOUS, UVRisk.HIGH.severity)
        assertEquals(Severity.CRITICAL, UVRisk.VERY_HIGH.severity)
        assertEquals(Severity.CRITICAL, UVRisk.EXTREME.severity)
    }
}
