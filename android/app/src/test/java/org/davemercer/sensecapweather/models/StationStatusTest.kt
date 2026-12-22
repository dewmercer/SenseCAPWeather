// android/app/src/test/java/org/davemercer/sensecapweather/models/StationStatusTest.kt
//
// Purpose:
//   Tests for the station warnings and status parsing.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.models

import org.davemercer.sensecapweather.networking.SenseCAPClient
import org.davemercer.sensecapweather.networking.SenseCAPException
import org.junit.Assert.assertEquals
import org.junit.Assert.assertThrows
import org.junit.Test
import java.time.Instant

/** Port of ios/SenseCAP_WeatherTests/Models/StationStatusTests.swift. */
class StationStatusTest {
    /** The fixed "current time". */
    private val now: Instant = Instant.ofEpochSecond(1_800_000_000)
    /** A healthy station's status. */
    private val healthy = StationStatus(isOnline = true, isBatteryLow = false, batteryPercent = 100, reportIntervalMinutes = 5)

    /** A healthy station has no warnings. */
    @Test fun noWarningsWhenHealthy() =
        assertEquals(emptyList<StationWarning>(), StationHealth.warnings(now.minusSeconds(600), healthy, now))

    /** Readings over 30 minutes old are stale. */
    @Test fun staleWarning() {
        val latest = now.minusSeconds(31 * 60)
        assertEquals(listOf(StationWarning.Stale(latest)), StationHealth.warnings(latest, null, now))
    }

    /** A long report interval raises the stale threshold. */
    @Test fun staleThresholdFollowsReportInterval() {
        val slow = StationStatus(true, false, null, 20)
        assertEquals(60L * 60, StationHealth.staleThresholdSeconds(slow))
        assertEquals(emptyList<StationWarning>(), StationHealth.warnings(now.minusSeconds(45 * 60), slow, now))
    }

    /** Offline and low battery warnings, with stale replacing offline. */
    @Test fun offlineAndBatteryWarnings() {
        val bad = StationStatus(false, true, 12, 5)
        assertEquals(listOf(StationWarning.Offline, StationWarning.BatteryLow(12)), StationHealth.warnings(now, bad, now))
        val latest = now.minusSeconds(3600)
        assertEquals(listOf(StationWarning.Stale(latest), StationWarning.BatteryLow(12)), StationHealth.warnings(latest, bad, now))
    }

    /** The status response parses, and an empty one throws. */
    @Test fun parseStationStatus() {
        val json = """{"code":"0","data":[{"device_eui":"X","latest_message_time":"2026-11-28T17:20:35.046Z","online_status":1,"battery_status":1,"battery_digit":100,"report_frequency":5}]}"""
        assertEquals(healthy, SenseCAPClient.parseStationStatus(json))
        val low = """{"code":"0","data":[{"online_status":0,"battery_status":0,"battery_digit":9,"report_frequency":-1}]}"""
        assertEquals(StationStatus(false, true, 9, null), SenseCAPClient.parseStationStatus(low))
        assertThrows(SenseCAPException::class.java) { SenseCAPClient.parseStationStatus("""{"code":"0","data":[]}""") }
    }
}
