package org.davemercer.sensecapweather.networking

import org.davemercer.sensecapweather.models.DailyForecastPeriod
import org.davemercer.sensecapweather.models.ForecastModel
import org.davemercer.sensecapweather.models.HourlyForecastPeriod
import kotlin.coroutines.cancellation.CancellationException

/**
 * NWS first, Open-Meteo on any failure other than cancellation (outside the US, or an NWS outage)
 * — a port of ios/SenseCAP_Weather/Networking/ForecastService.swift.
 */
class ForecastService(
    private val nws: NWSClient = NWSClient(),
    private val openMeteo: OpenMeteoForecastClient = OpenMeteoForecastClient(),
) {
    /**
     * Hourly periods for a position; see [NWSClient.fetchHourly].
     * @param model [ForecastModel.AUTOMATIC] (default) tries NWS first; any other model goes straight to
     *   Open-Meteo with no NWS attempt and no fallback.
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
     * @param model [ForecastModel.AUTOMATIC] (default) tries NWS first; any other model goes straight to
     *   Open-Meteo with no NWS attempt and no fallback.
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
