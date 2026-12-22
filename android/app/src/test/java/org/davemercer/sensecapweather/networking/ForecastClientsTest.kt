// android/app/src/test/java/org/davemercer/sensecapweather/networking/ForecastClientsTest.kt
//
// Purpose:
//   Tests for the air quality, NWS, alerts and Open-Meteo clients and the forecast service.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.networking

import kotlinx.coroutines.test.runTest
import org.davemercer.sensecapweather.R
import org.davemercer.sensecapweather.models.ForecastModel
import org.davemercer.sensecapweather.models.HistoryRange
import org.davemercer.sensecapweather.models.NWSAlertSeverity
import org.davemercer.sensecapweather.models.WeatherIconKey
import kotlinx.coroutines.CoroutineStart
import kotlinx.coroutines.launch
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Assert.fail
import org.junit.Test
import java.time.Instant
import java.time.ZoneOffset
import java.time.format.DateTimeFormatter

/**
 * Ports of ios/SenseCAP_WeatherTests/Networking/{AirQualityClient,NWSClient,NWSAlertsClient,
 * OpenMeteoForecastClient,ForecastService}Tests.swift.
 */
class ForecastClientsTest {
    /** The mock server for each test. */
    private val mock = MockServer()

    /** Shuts the mock server down. */
    @After fun tearDown() = mock.close()

    /** @return an air quality client pointed at the mock. */
    private val airQuality get() = AirQualityClient(baseUrl = "${mock.base}/v1/air-quality")
    /** @return an NWS forecast client pointed at the mock. */
    private val nws get() = NWSClient(baseUrl = mock.base)
    /** @return an NWS alerts client pointed at the mock. */
    private val alerts get() = NWSAlertsClient(baseUrl = mock.base)
    /** @return an Open-Meteo forecast client pointed at the mock. */
    private val openMeteo get() = OpenMeteoForecastClient(baseUrl = "${mock.base}/v1/forecast")
    /** @return the forecast service built on both forecast clients. */
    private val service get() = ForecastService(NWSClient(baseUrl = "${mock.base}/nws"), OpenMeteoForecastClient(baseUrl = "${mock.base}/om"))

    /**
     * An NWS /points response linking to forecast URLs on the mock.
     * @param prefix path prefix for those URLs.
     * @return the JSON text.
     */
    private fun pointsBody(prefix: String = "") =
        """{"properties": {"forecast": "${mock.base}$prefix/gridpoints/X/1,2/forecast", "forecastHourly": "${mock.base}$prefix/gridpoints/X/1,2/forecast/hourly"}}"""

    // AirQualityClient

    /** The current air quality reading parses. */
    @Test fun fetchCurrentParsesReading() = runTest {
        mock.respond { 200 to """{"current": {"us_aqi": 42, "pm2_5": 5.5, "pm10": 10.1, "time": "2024-01-01T00:00"}}""" }
        val reading = airQuality.fetchCurrent(0.0, 0.0)
        assertEquals(42, reading.aqi)
        assertEquals(5.5, reading.pm2_5!!, 0.0)
        assertEquals(10.1, reading.pm10!!, 0.0)
        assertEquals(Instant.parse("2024-01-01T00:00:00Z"), reading.time)
    }

    /** A malformed response throws. */
    @Test fun fetchCurrentMalformedResponseThrows() = runTest {
        mock.respond { 200 to """{"current": {}}""" }
        try {
            airQuality.fetchCurrent(0.0, 0.0); fail()
        } catch (_: ServiceException.Malformed) {
        }
    }

    /** An HTTP error throws. */
    @Test fun fetchCurrentHTTPErrorThrows() = runTest {
        mock.respond { 500 to "" }
        try {
            airQuality.fetchCurrent(0.0, 0.0); fail()
        } catch (e: ServiceException.Http) {
            assertEquals(500, e.code)
        }
    }

    /** The forecast has hourly and daily values. */
    @Test fun fetchForecastBucketsHourlyAndDaily() = runTest {
        mock.respond { 200 to """{"hourly": {"time": ["2024-01-01T05:00", "2024-01-01T10:00"], "us_aqi": [30, 60]}}""" }
        val forecast = airQuality.fetchForecast(0.0, 0.0, ZoneOffset.UTC)
        assertEquals(2, forecast.hourly.size)
        assertEquals(60, forecast.daily["2024-01-01"])
    }

    /** History keeps only readings inside the range. */
    @Test fun fetchHistoryFiltersToWindow() = runTest {
        val format = DateTimeFormatter.ofPattern("yyyy-MM-dd'T'HH:mm").withZone(ZoneOffset.UTC)
        val now = Instant.now()
        val inWindow = format.format(now.minusSeconds(3600))
        val outOfWindow = format.format(now.minusSeconds(10 * 24 * 3600))
        mock.respond { 200 to """{"hourly": {"time": ["$outOfWindow", "$inWindow"], "us_aqi": [10, 20]}}""" }
        val points = airQuality.fetchHistory(0.0, 0.0, HistoryRange.DAY)
        assertEquals(listOf(20.0), points.map { it.value })
    }

    // NWSClient

    /** NWS hourly periods parse and are limited. */
    @Test fun fetchHourlyParsesPeriodsAndTruncates() = runTest {
        val periods = (0 until 30).joinToString(",") { hour ->
            """{"startTime": "2024-01-01T${"%02d".format(hour)}:00:00+00:00", "temperature": 50, "temperatureUnit": "F",
               "shortForecast": "Sunny", "isDaytime": true, "probabilityOfPrecipitation": {"value": 10},
               "windSpeed": "10 mph", "windDirection": "NW", "windGust": "20 mph"}"""
        }
        mock.respond { r -> 200 to if (r.url.encodedPath.contains("/points/")) pointsBody() else """{"properties": {"periods": [$periods]}}""" }
        val result = nws.fetchHourly(47.6, -122.3, 24)
        assertEquals(24, result.size)
        assertEquals(WeatherIconKey.SUN, result[0].iconKey)
        assertEquals(10, result[0].pop)
        assertEquals("10 mph", result[0].windSpeed)
        assertEquals("NW", result[0].windDirection)
        assertEquals("20 mph", result[0].windGust)
        assertEquals(2, mock.requests.size)
        assertEquals("/points/47.6,-122.3", mock.requests[0].url.encodedPath)
    }

    /** NWS day and night periods pair into a day. */
    @Test fun fetchDailyPairsDayAndNightPeriods() = runTest {
        val periods = """[
            {"startTime": "2024-01-01T06:00:00+00:00", "temperature": 70, "temperatureUnit": "F", "shortForecast": "Sunny", "isDaytime": true,
             "windSpeed": "10 mph", "windDirection": "NW", "windGust": "20 mph"},
            {"startTime": "2024-01-01T18:00:00+00:00", "temperature": 50, "temperatureUnit": "F", "shortForecast": "Clear", "isDaytime": false,
             "windSpeed": "5 mph", "windDirection": "N"}]"""
        mock.respond { r -> 200 to if (r.url.encodedPath.contains("/points/")) pointsBody() else """{"properties": {"periods": $periods}}""" }
        val day = nws.fetchDaily(47.6, -122.3, 7).single()
        assertEquals(70, day.high)
        assertEquals(50, day.low)
        assertEquals("10 mph", day.windSpeed)
        assertEquals("NW", day.windDirection)
        assertEquals("20 mph", day.windGust)
    }

    /** A location without grid URLs throws "no forecast". */
    @Test fun missingGridURLsThrowsNoForecastForLocation() = runTest {
        mock.respond { 200 to """{"properties": {}}""" }
        try {
            nws.fetchHourly(0.0, 0.0); fail()
        } catch (_: ServiceException.NoForecastForLocation) {
        }
    }

    /** An NWS HTTP error throws. */
    @Test fun nwsHTTPErrorStatusThrows() = runTest {
        mock.respond { 503 to "" }
        try {
            nws.fetchHourly(0.0, 0.0); fail()
        } catch (e: ServiceException.Http) {
            assertEquals(503, e.code)
        }
    }

    /** NWS requests carry the Android User-Agent. */
    @Test fun requestIncludesAndroidUserAgent() = runTest {
        mock.respond { 200 to pointsBody() }
        runCatching { nws.fetchHourly(0.0, 0.0) }
        assertEquals(NWS_USER_AGENT, mock.requests[0].headers["User-Agent"])
        assertTrue(NWS_USER_AGENT.startsWith("SenseCAPWeather-Android/"))
    }

    // NWSAlertsClient

    /** The alerts URL rounds coordinates to four places. */
    @Test fun alertsURLRoundsToFourPlaces() =
        assertEquals(
            "https://api.weather.gov/alerts/active?point=47.1235,-122.9877&status=actual",
            NWSAlertsClient().alertsURL(47.123456, -122.987654),
        )

    /** The alerts URL trims trailing zeros. */
    @Test fun alertsURLTrimsTrailingZeros() =
        assertEquals("https://api.weather.gov/alerts/active?point=47.5,-122&status=actual", NWSAlertsClient().alertsURL(47.5, -122.0))

    /** Alerts are parsed and the request headers sent. */
    @Test fun fetchActiveParsesAlertsAndSendsHeaders() = runTest {
        mock.respond {
            200 to """{"features": [{"properties": {"event": "Wind Advisory", "headline": "h", "severity": "Severe", "ends": "2099-01-01T00:00:00+00:00"}}]}"""
        }
        val result = alerts.fetchActive(47.6, -122.3)
        assertEquals(listOf("Wind Advisory"), result.map { it.event })
        assertEquals(NWSAlertSeverity.SEVERE, result[0].severity)
        assertEquals(NWS_USER_AGENT, mock.requests[0].headers["User-Agent"])
        assertEquals("application/geo+json", mock.requests[0].headers["Accept"])
    }

    /** A location outside NWS coverage gives no alerts. */
    @Test fun outOfCoverageReturnsNoAlerts() = runTest {
        mock.respond { 400 to """{"detail": "out of bounds"}""" }
        assertTrue(alerts.fetchActive(51.5, -0.1).isEmpty())
    }

    /** An alerts server error throws. */
    @Test fun alertsServerErrorThrows() = runTest {
        mock.respond { 503 to "" }
        try {
            alerts.fetchActive(47.6, -122.3); fail()
        } catch (e: ServiceException.Http) {
            assertEquals(503, e.code)
        }
    }

    // OpenMeteoForecastClient

    /** Open-Meteo hourly WMO codes parse and are limited. */
    @Test fun openMeteoHourlyParsesWMOCodesAndTruncates() = runTest {
        mock.respond {
            200 to """{"hourly": {"time": ["2024-01-01T00:00", "2024-01-01T01:00"], "temperature_2m": [50, 52],
                "weather_code": [0, 61], "is_day": [1, 0], "precipitation_probability": [0, 40]}}"""
        }
        val periods = openMeteo.fetchHourly(0.0, 0.0, 1)
        assertEquals(1, periods.size)
        assertEquals(WeatherIconKey.SUN, periods[0].iconKey)
        assertEquals(50, periods[0].temperature)
    }

    /** Open-Meteo daily high, low and code parse. */
    @Test fun openMeteoDailyParsesHighLowAndCode() = runTest {
        mock.respond { 200 to """{"daily": {"time": ["2024-01-01"], "temperature_2m_max": [75], "temperature_2m_min": [55], "weather_code": [61]}}""" }
        val day = openMeteo.fetchDaily(0.0, 0.0, 7).single()
        assertEquals(75, day.high)
        assertEquals(55, day.low)
        assertEquals(WeatherIconKey.RAIN, day.iconKey)
        assertEquals(R.string.condition_rain, day.shortForecastRes)
        assertEquals(Instant.parse("2024-01-01T12:00:00Z"), day.date)
    }

    /** A gust well above the wind is shown. */
    @Test fun openMeteoWindAndGustAboveThreshold() = runTest {
        mock.respond {
            200 to """{"hourly": {"time": ["2024-01-01T00:00"], "temperature_2m": [50], "weather_code": [0], "is_day": [1],
                "wind_speed_10m": [10], "wind_gusts_10m": [25], "wind_direction_10m": [315]}}"""
        }
        val p = openMeteo.fetchHourly(0.0, 0.0, 1)[0]
        assertEquals("10 mph", p.windSpeed)
        assertEquals("NW", p.windDirection)
        assertEquals("25 mph", p.windGust)
    }

    /** A small gust is omitted. */
    @Test fun openMeteoOmitsGustBelowThreshold() = runTest {
        mock.respond {
            200 to """{"hourly": {"time": ["2024-01-01T00:00"], "temperature_2m": [50], "weather_code": [0], "is_day": [1],
                "wind_speed_10m": [10], "wind_gusts_10m": [14], "wind_direction_10m": [315]}}"""
        }
        assertNull(openMeteo.fetchHourly(0.0, 0.0, 1)[0].windGust)
    }

    /** Open-Meteo daily wind parses. */
    @Test fun openMeteoDailyParsesWind() = runTest {
        mock.respond {
            200 to """{"daily": {"time": ["2024-01-01"], "temperature_2m_max": [75], "temperature_2m_min": [55], "weather_code": [61],
                "wind_speed_10m_max": [12], "wind_gusts_10m_max": [30], "wind_direction_10m_dominant": [180]}}"""
        }
        val day = openMeteo.fetchDaily(0.0, 0.0, 7)[0]
        assertEquals("12 mph", day.windSpeed)
        assertEquals("S", day.windDirection)
        assertEquals("30 mph", day.windGust)
    }

    /** A malformed Open-Meteo response throws. */
    @Test fun openMeteoMalformedResponseThrows() = runTest {
        mock.respond { 200 to "not json" }
        try {
            openMeteo.fetchHourly(0.0, 0.0); fail()
        } catch (_: ServiceException.Malformed) {
        }
    }

    /** Arrays of different lengths don't fail. */
    @Test fun openMeteoMismatchedArrayLengthsAreTolerated() = runTest {
        mock.respond {
            200 to """{"hourly": {"time": ["2024-01-01T00:00", "2024-01-01T01:00"], "temperature_2m": [50, 52], "weather_code": [61], "is_day": [1, 1]}}"""
        }
        val periods = openMeteo.fetchHourly(0.0, 0.0, 2)
        assertEquals(2, periods.size)
        assertEquals(WeatherIconKey.SUN, periods[1].iconKey)
    }

    // ForecastService

    /** NWS is used when it works. */
    @Test fun usesNWSWhenItSucceeds() = runTest {
        mock.respond { r ->
            200 to when {
                r.url.encodedPath.contains("/points/") -> pointsBody("/nws")
                else -> """{"properties": {"periods": [{"startTime": "2024-01-01T00:00:00+00:00", "temperature": 70, "temperatureUnit": "F", "shortForecast": "Sunny", "isDaytime": true}]}}"""
            }
        }
        assertEquals(70, service.fetchHourly(47.6, -122.3, 1).single().temperature)
    }

    /** Open-Meteo is used when NWS fails. */
    @Test fun fallsBackToOpenMeteoWhenNWSFails() = runTest {
        mock.respond { r ->
            if (r.url.encodedPath.startsWith("/nws")) 503 to ""
            else 200 to """{"hourly": {"time": ["2024-01-01T00:00"], "temperature_2m": [55], "weather_code": [3], "is_day": [1]}}"""
        }
        val p = service.fetchHourly(47.6, -122.3, 1).single()
        assertEquals(55, p.temperature)
        assertEquals("F", p.unit)
    }

    /** The daily forecast falls back too. */
    @Test fun fallsBackForDailyForecastToo() = runTest {
        mock.respond { r ->
            if (r.url.encodedPath.startsWith("/nws")) 503 to ""
            else 200 to """{"daily": {"time": ["2024-01-01"], "temperature_2m_max": [80], "temperature_2m_min": [60], "weather_code": [0]}}"""
        }
        assertEquals(80, service.fetchDaily(47.6, -122.3, 1).single().high)
    }

    // Forecast source (named model)

    /** A one-hour Open-Meteo hourly forecast response. */
    private val omHourly = """{"hourly": {"time": ["2024-01-01T00:00"], "temperature_2m": [55], "weather_code": [3], "is_day": [1]}}"""

    /** A given model id must be sent as the `models` query parameter; none by default. */
    @Test fun modelParameterAddedWhenGivenAndAbsentByDefault() = runTest {
        mock.respond { 200 to omHourly }
        openMeteo.fetchHourly(1.0, 2.0, 1, model = "ecmwf_ifs025")
        assertTrue(mock.requests.single().url.query!!.contains("models=ecmwf_ifs025"))
        mock.requests.clear()
        openMeteo.fetchHourly(1.0, 2.0, 1)
        assertFalse(mock.requests.single().url.query!!.contains("models="))
    }

    /** A named model must go straight to Open-Meteo for a US location: zero requests may reach NWS. */
    @Test fun namedModelSkipsNws() = runTest {
        mock.respond { 200 to omHourly }
        assertEquals(55, service.fetchHourly(47.6, -122.3, 1, ForecastModel.ECMWF).single().temperature)
        assertFalse(mock.requests.any { it.url.encodedPath.startsWith("/nws") })
        assertTrue(mock.requests.all { it.url.query!!.contains("models=ecmwf_ifs025") })
    }

    /** If the chosen model's Open-Meteo request fails, the error surfaces; NWS must not be tried as a silent fallback. */
    @Test fun namedModelFailureDoesNotFallBackToNws() = runTest {
        mock.respond { 500 to "" }
        try {
            service.fetchDaily(47.6, -122.3, 1, ForecastModel.GFS); fail()
        } catch (_: ServiceException.Http) {
        }
        assertFalse(mock.requests.any { it.url.encodedPath.startsWith("/nws") })
    }

    /** Automatic (the default) keeps today's NWS-first behaviour. */
    @Test fun automaticStillTriesNwsFirst() = runTest {
        mock.respond { 503 to "" }
        try {
            service.fetchHourly(47.6, -122.3, 1, ForecastModel.AUTOMATIC)
        } catch (_: Exception) {
        }
        assertTrue(mock.requests.first().url.encodedPath.startsWith("/nws"))
    }

    /** Cancelling a named-model fetch must end as a cancellation, never as a swallowed failure. */
    @Test fun namedModelCancellationPropagates() = runTest {
        mock.respond { 200 to omHourly }
        val job = launch(start = CoroutineStart.LAZY) { service.fetchHourly(1.0, 2.0, 1, ForecastModel.ICON) }
        job.cancel()
        job.join()
        assertTrue(job.isCancelled)
    }

    /** Models with a short horizon (e.g. Météo-France) return all-null entries past it; those must be dropped, not rendered as sunny days with no temperatures. */
    @Test fun openMeteoPeriodsWithNoDataAreDropped() = runTest {
        mock.respond { 200 to """{"hourly": {"time": ["2024-01-01T00:00", "2024-01-01T01:00"], "temperature_2m": [55, null], "weather_code": [3, null], "is_day": [1, null]}}""" }
        assertEquals(1, openMeteo.fetchHourly(0.0, 0.0, 2).size)
        mock.respond { 200 to """{"daily": {"time": ["2024-01-01", "2024-01-02"], "temperature_2m_max": [80, null], "temperature_2m_min": [60, null], "weather_code": [0, null]}}""" }
        assertEquals(1, openMeteo.fetchDaily(0.0, 0.0, 2).size)
    }
}
