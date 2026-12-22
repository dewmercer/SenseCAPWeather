// android/app/src/main/java/org/davemercer/sensecapweather/networking/ForecastService.kt
//
// Purpose:
//   Chooses the forecast source: the selected Open-Meteo model, or NWS with Open-Meteo as fallback.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.networking

import org.davemercer.sensecapweather.models.DailyForecastPeriod
import org.davemercer.sensecapweather.models.ForecastModel
import org.davemercer.sensecapweather.models.HourlyForecastPeriod
import kotlin.coroutines.cancellation.CancellationException

/**
 * NWS first, Open-Meteo on any failure other than cancellation (outside the US, or an NWS outage) — a port of
 * ios/SenseCAP_Weather/Networking/ForecastService.swift.
 * @param nws the NWS client.
 * @param openMeteo the Open-Meteo client.
 */
class ForecastService(
    private val nws: NWSClient = NWSClient(),
    private val openMeteo: OpenMeteoForecastClient = OpenMeteoForecastClient(),
) {
    /**
     * Hourly periods for a position; see [NWSClient.fetchHourly].
     * @param latitude degrees.
     * @param longitude degrees.
     * @param hours how many periods to return.
     * @param model [ForecastModel.AUTOMATIC] (default) tries NWS first; any other model goes straight to Open-Meteo
     *     with no NWS attempt and no fallback.
     * @return the periods.
     * @throws ServiceException when the last source tried fails.
     * @throws java.util.concurrent.CancellationException if the coroutine is cancelled.
     */
    suspend fun fetchHourly(latitude: Double, longitude: Double, hours: Int = 24, model: ForecastModel = ForecastModel.AUTOMATIC): List<HourlyForecastPeriod> {
        model.openMeteoId?.let { return openMeteo.fetchHourly(latitude, longitude, hours, it) }
        return try {
            nws.fetchHourly(latitude, longitude, hours)
        } catch (e: CancellationException) {
            throw e
        } catch (_: Exception) {
            openMeteo.fetchHourly(latitude, longitude, hours)
        }
    }

    /**
     * Daily periods for a position; see [NWSClient.fetchDaily].
     * @param latitude degrees.
     * @param longitude degrees.
     * @param days how many days to return.
     * @param model [ForecastModel.AUTOMATIC] (default) tries NWS first; any other model goes straight to Open-Meteo
     *     with no NWS attempt and no fallback.
     * @return the periods.
     * @throws ServiceException when the last source tried fails.
     * @throws java.util.concurrent.CancellationException if the coroutine is cancelled.
     */
    suspend fun fetchDaily(latitude: Double, longitude: Double, days: Int = 7, model: ForecastModel = ForecastModel.AUTOMATIC): List<DailyForecastPeriod> {
        model.openMeteoId?.let { return openMeteo.fetchDaily(latitude, longitude, days, it) }
        return try {
            nws.fetchDaily(latitude, longitude, days)
        } catch (e: CancellationException) {
            throw e
        } catch (_: Exception) {
            openMeteo.fetchDaily(latitude, longitude, days)
        }
    }
}
