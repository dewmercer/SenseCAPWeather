// android/app/src/main/java/org/davemercer/sensecapweather/networking/NWSAlertsClient.kt
//
// Purpose:
//   Client for the National Weather Service's active alerts at a point.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.networking

import okhttp3.OkHttpClient
import org.davemercer.sensecapweather.models.NWSAlert
import java.math.BigDecimal
import java.math.RoundingMode
import java.time.Instant

/**
 * NWS active alerts at a point — a port of ios/SenseCAP_Weather/Networking/NWSAlertsClient.swift.
 * @param http the OkHttp client.
 * @param baseUrl the API root (tests override it).
 */
class NWSAlertsClient(private val http: OkHttpClient = Http.client, private val baseUrl: String = NWSClient.HOST) {
    /**
     * Builds the alerts URL.
     * @param latitude degrees.
     * @param longitude degrees.
     * @return the alerts URL for the position, rounded to 4 decimal places (trailing zeros dropped).
     */
    fun alertsURL(latitude: Double, longitude: Double): String =
        "$baseUrl/alerts/active?point=${rounded(latitude)},${rounded(longitude)}&status=actual"

    /**
     * Fetches the alerts in force at a position.
     * @param latitude degrees.
     * @param longitude degrees.
     * @param now the current time, for dropping expired alerts.
     * @return the alerts, normalised; empty outside NWS coverage (HTTP 400).
     * @throws ServiceException on any other failure (the UI then says it couldn't check).
     */
    suspend fun fetchActive(latitude: Double, longitude: Double, now: Instant = Instant.now()): List<NWSAlert> {
        val (status, body) = fetchText(
            http, alertsURL(latitude, longitude),
            mapOf("User-Agent" to NWS_USER_AGENT, "Accept" to "application/geo+json"),
            acceptStatuses = setOf(400),
        )
        return if (status == 400) emptyList() else NWSAlert.normalize(body, now)
    }

    /**
     * Formats a coordinate.
     * @param value degrees.
     * @return [value] to 4 decimal places, half away from zero, without trailing zeros.
     */
    /** [value] to 4 decimal places, half away from zero, without trailing zeros. */
    private fun rounded(value: Double): String =
        BigDecimal(value.toString()).setScale(4, RoundingMode.HALF_UP).stripTrailingZeros().toPlainString()
}
