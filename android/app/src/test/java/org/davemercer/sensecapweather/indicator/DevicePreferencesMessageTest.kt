// android/app/src/test/java/org/davemercer/sensecapweather/indicator/DevicePreferencesMessageTest.kt
//
// Purpose:
//   Tests for the settings message and the device names used in pairing.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.indicator

import org.davemercer.sensecapweather.formatting.PressureUnit
import org.davemercer.sensecapweather.formatting.RainUnit
import org.davemercer.sensecapweather.formatting.SpeedUnit
import org.davemercer.sensecapweather.formatting.TemperatureUnit
import org.davemercer.sensecapweather.formatting.UnitPreferences
import org.davemercer.sensecapweather.models.ForecastModel
import org.davemercer.sensecapweather.models.TileOrder
import org.davemercer.sensecapweather.models.WindArrowConvention
import org.json.JSONObject
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

/** The "sensecap-prefs" message (DevicePreferencesMessageTests.swift). */
class DevicePreferencesMessageTest {
    /** Units used by every test. */
    private val units = UnitPreferences(TemperatureUnit.CELSIUS, PressureUnit.HPA, SpeedUnit.KPH, RainUnit.INCHES)

    /** Every setting is sent in the form the firmware reads. */
    @Test fun sendsEverySetting() {
        val message = JSONObject(
            DevicePreferencesMessage.encode(units, listOf("4105", "air_quality"), listOf("4099"), ForecastModel.fromStorage("gfs_seamless"), WindArrowConvention.fromStorage("to"))
                .toString(Charsets.UTF_8),
        )
        val expected = mapOf(
            "temperature" to "celsius", "pressure" to "hPa", "speed" to "kph", "rain" to "in", "tileOrder" to "4105,air_quality",
            "hiddenTiles" to "4099", "forecastModel" to "gfs_seamless", "windArrowConvention" to "to",
        )
        assertEquals(expected.keys, message.keys().asSequence().toSet())
        expected.forEach { (key, value) -> assertEquals(value, message.getString(key)) }
    }

    /** A long tile order loses its last IDs, and the hidden tiles are kept. */
    @Test fun longTileOrderIsShortened() {
        val ids = (4000 until 4200).map { it.toString() }
        val bytes = DevicePreferencesMessage.encode(units, ids, listOf("4099"), ForecastModel.fromStorage(null), WindArrowConvention.fromStorage(null))
        val message = JSONObject(bytes.toString(Charsets.UTF_8))
        val sent = TileOrder.decode(message.getString("tileOrder"))
        assertTrue(bytes.size <= DevicePreferencesMessage.MAX_BYTES)
        assertTrue(sent.size > 30)
        assertEquals(ids.take(sent.size), sent)
        assertEquals("4099", message.getString("hiddenTiles"))
    }

    /** Each kind of device is recognised by its name, which is shown in a friendlier form. */
    @Test fun deviceNames() {
        assertTrue(PairableDeviceName.isReTerminal("PROV_E1002_A1B2C3"))
        assertEquals("reTerminal E1002 (A1B2C3)", PairableDeviceName.display("PROV_E1002_A1B2C3"))
        // An Indicator whose address happens to start with E1002.
        assertFalse(PairableDeviceName.isReTerminal("PROV_E1002A"))
        assertEquals("SenseCAP Indicator (E1002A)", PairableDeviceName.display("PROV_E1002A"))
        assertEquals("SenseCAP Indicator (FA0064)", PairableDeviceName.display("PROV_FA0064"))
        // Someone else's device that uses the same pairing protocol.
        assertEquals("PROV_Kitchen", PairableDeviceName.display("PROV_Kitchen"))
        assertEquals("PROV_FA00641", PairableDeviceName.display("PROV_FA00641"))
    }
}
