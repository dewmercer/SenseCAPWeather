// android/app/src/main/java/org/davemercer/sensecapweather/indicator/DevicePreferencesMessage.kt
//
// Purpose:
//   The display settings sent to a reTerminal E1002 while pairing, and telling it apart from an Indicator.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.indicator

import org.davemercer.sensecapweather.formatting.UnitPreferences
import org.davemercer.sensecapweather.models.ForecastModel
import org.davemercer.sensecapweather.models.TileOrder
import org.davemercer.sensecapweather.models.WindArrowConvention
import org.json.JSONObject

/** Tells the two kinds of device that can be paired apart by the name they advertise. */
object PairableDeviceName {
    /**
     * How a reTerminal E1002's name starts (NAME_PREFIX in seeed_studio/shared/epaper_app/setup.c). The second underscore keeps it
     * distinct from an Indicator's "PROV_" and six digits.
     */
    private const val RETERMINAL_PREFIX = "PROV_E1002_"

    /**
     * An Indicator's name: "PROV_" (s_name_prefix in seeed_studio/shared/weather_core/net/provisioning.c), then the last
     * six hexadecimal digits of its address, which are the first group.
     */
    private val INDICATOR_NAME = Regex("PROV_([0-9A-Fa-f]{6})")

    /**
     * Whether a device is a reTerminal E1002.
     * @param name the advertised name.
     * @return false for an Indicator.
     */
    fun isReTerminal(name: String): Boolean = name.startsWith(RETERMINAL_PREFIX)

    /**
     * The name to show.
     * @param name the advertised name.
     * @return "reTerminal E1002 (A1B2C3)" or "SenseCAP Indicator (A1B2C3)", or any other device's name unchanged.
     */
    fun display(name: String): String {
        if (isReTerminal(name)) return "reTerminal E1002 (${name.removePrefix(RETERMINAL_PREFIX)})"
        val address = INDICATOR_NAME.matchEntire(name)?.groupValues?.get(1) ?: return name
        return "SenseCAP Indicator ($address)"
    }
}

/**
 * Builds the "sensecap-prefs" message, which gives a reTerminal E1002 this app's display settings, since the device has
 * no settings screen of its own. A port of DevicePreferencesMessage.swift; the firmware's seeed_studio/shared/epaper_app/model/prefs.c
 * reads it. An Indicator is never sent one: its settings are its own.
 */
object DevicePreferencesMessage {
    /** The firmware's endpoint for this message. */
    const val ENDPOINT = "sensecap-prefs"

    /** Largest message sent, in bytes. Bluetooth allows 512 per value; this leaves some room. */
    const val MAX_BYTES = 480

    /**
     * Encodes the settings as JSON. If that's too big, drops IDs from the end of the tile order, then of the hidden
     * tiles, until it fits: the last tiles matter least, and the device puts unlisted ones last anyway.
     * @param units display units.
     * @param tileOrder the user's tile order; empty for the default.
     * @param hiddenTiles tiles switched off.
     * @param model forecast source.
     * @param windArrows which way wind arrows point.
     * @return at most [MAX_BYTES] bytes. The other fields are short, so it always fits in the end.
     */
    fun encode(
        units: UnitPreferences,
        tileOrder: List<String>,
        hiddenTiles: List<String>,
        model: ForecastModel,
        windArrows: WindArrowConvention,
    ): ByteArray {
        var order = tileOrder
        var hidden = hiddenTiles
        while (true) {
            val message = JSONObject()
                .put("temperature", units.temperature.storageValue)
                .put("pressure", units.pressure.storageValue)
                .put("speed", units.speed.storageValue)
                .put("rain", units.rain.storageValue)
                .put("tileOrder", TileOrder.encode(order))
                .put("hiddenTiles", TileOrder.encode(hidden))
                .put("forecastModel", model.storageValue)
                .put("windArrowConvention", windArrows.storageValue)
                .toString().toByteArray(Charsets.UTF_8)
            when {
                message.size <= MAX_BYTES || (order.isEmpty() && hidden.isEmpty()) -> return message
                order.isNotEmpty() -> order = order.dropLast(1)
                else -> hidden = hidden.dropLast(1)
            }
        }
    }
}
