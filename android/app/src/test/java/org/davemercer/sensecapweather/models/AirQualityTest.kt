// android/app/src/test/java/org/davemercer/sensecapweather/models/AirQualityTest.kt
//
// Purpose:
//   Tests for the AQI tiers and the AQI forecast lookups.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.models

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import java.time.Instant
import java.time.ZoneOffset

/** Port of ios/SenseCAP_WeatherTests/Models/AirQualityTests.swift. */
class AirQualityTest {
    /** Tier boundaries. */
    @Test fun tiers() {
        assertEquals(AQIRisk.GOOD, AQIRisk.tier(0))
        assertEquals(AQIRisk.GOOD, AQIRisk.tier(50))
        assertEquals(AQIRisk.MODERATE, AQIRisk.tier(51))
        assertEquals(AQIRisk.MODERATE, AQIRisk.tier(100))
        assertEquals(AQIRisk.UNHEALTHY_SENSITIVE, AQIRisk.tier(101))
        assertEquals(AQIRisk.UNHEALTHY, AQIRisk.tier(151))
        assertEquals(AQIRisk.VERY_UNHEALTHY, AQIRisk.tier(201))
        assertEquals(AQIRisk.HAZARDOUS, AQIRisk.tier(301))
        assertEquals(AQIRisk.HAZARDOUS, AQIRisk.tier(500))
    }

    /** Each tier has its severity. */
    @Test fun severityMapping() {
        assertEquals(Severity.GOOD, AQIRisk.GOOD.severity)
        assertEquals(Severity.WARNING, AQIRisk.MODERATE.severity)
        assertEquals(Severity.SERIOUS, AQIRisk.UNHEALTHY_SENSITIVE.severity)
        assertEquals(Severity.CRITICAL, AQIRisk.UNHEALTHY.severity)
        assertEquals(Severity.CRITICAL, AQIRisk.VERY_UNHEALTHY.severity)
        assertEquals(Severity.CRITICAL, AQIRisk.HAZARDOUS.severity)
    }

    /** An exact hour is found. */
    @Test fun nearestHourlyExactMatch() =
        assertEquals(5, AQIForecast(mapOf(1_000L to 5), emptyMap()).nearestHourlyAQI(Instant.ofEpochSecond(1)))

    /** A nearby hour within the tolerance is used. */
    @Test fun nearestHourlyWithinTolerance() =
        assertEquals(5, AQIForecast(mapOf(1_000L to 5, 10_000_000L to 9), emptyMap()).nearestHourlyAQI(Instant.ofEpochSecond(61), 30 * 60))

    /** No value outside the tolerance. */
    @Test fun nearestHourlyOutsideToleranceReturnsNull() =
        assertNull(AQIForecast(mapOf(1_000L to 5), emptyMap()).nearestHourlyAQI(Instant.ofEpochSecond(3600), 0))

    /** The empty forecast has no entries. */
    @Test fun emptyForecastIsEmpty() {
        assertTrue(AQIForecast.EMPTY.hourly.isEmpty())
        assertTrue(AQIForecast.EMPTY.daily.isEmpty())
    }

    /** Daily lookup uses the yyyy-MM-dd key. */
    @Test fun dailyAQILookupAndKeyFormat() {
        val key = AQIForecast.dateKey(Instant.EPOCH, ZoneOffset.UTC)
        assertEquals("1970-01-01", key)
        assertEquals(42, AQIForecast(emptyMap(), mapOf(key to 42)).dailyAQI(Instant.EPOCH, ZoneOffset.UTC))
    }
}
