// android/app/src/main/java/org/davemercer/sensecapweather/networking/SenseCAPModels.kt
//
// Purpose:
//   Serializable types for the `view_latest_telemetry_data` response.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.networking

import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable

/**
 * `view_latest_telemetry_data`'s response — the one regularly shaped SenseCAP response, so it's decoded with
 * kotlinx.serialization (port of ios/SenseCAP_Weather/Networking/SenseCAPModels.swift).
 * @property code "0" on success; anything else is an app-level error described by [msg].
 * @property msg the error text, if any.
 * @property data readings per channel.
 */
@Serializable
data class LatestTelemetryResponse(val code: String, val msg: String? = null, val data: List<ChannelData>? = null)

/**
 * One channel of readings.
 * @property channelIndex the channel number, if given.
 * @property points its latest readings.
 */
/** One channel of readings. */
@Serializable
data class ChannelData(
    @SerialName("channel_index") val channelIndex: Int? = null,
    val points: List<TelemetryPoint>? = null,
)

/**
 * One measurement's latest reading.
 * @property measurementValue the raw value, or null when SenseCAP has none.
 * @property measurementId SenseCAP measurement_id.
 * @property time ISO 8601, e.g. "2024-01-01T00:00:00.000Z".
 */
@Serializable
data class TelemetryPoint(
    @SerialName("measurement_value") val measurementValue: Double? = null,
    @SerialName("measurement_id") val measurementId: String,
    val time: String,
)
