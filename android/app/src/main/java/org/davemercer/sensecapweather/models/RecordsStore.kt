// android/app/src/main/java/org/davemercer/sensecapweather/models/RecordsStore.kt
//
// Purpose:
//   The on-device daily weather summaries, the station records derived from them, and the store that
//   backfills and saves them.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.models

import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.withContext
import kotlinx.coroutines.sync.withLock
import kotlinx.serialization.Serializable
import kotlinx.serialization.builtins.MapSerializer
import kotlinx.serialization.builtins.serializer
import kotlinx.serialization.json.Json
import java.io.File
import java.time.Instant
import java.time.ZoneId
import kotlin.coroutines.cancellation.CancellationException
import kotlin.math.max
import org.davemercer.sensecapweather.formatting.roundHalfAwayFromZero

/**
 * One complete local day's summary, kept on the device so Records outlast SenseCAP's ~3-month history — a port of the
 * Swift `DayRecord`.
 * @property tmax the day's highest temperature, °C, or null.
 * @property tmin the day's lowest temperature, °C, or null.
 * @property gust the strongest Peak Wind Gust, m/s, or null.
 * @property rain mm, the sum of the increases in Rain Accumulation, to 0.01, or null.
 */
@Serializable
data class DayRecord(val tmax: Double? = null, val tmin: Double? = null, val gust: Double? = null, val rain: Double? = null) {
    /** True when the day has no data at all. */
    val isEmpty: Boolean get() = tmax == null && tmin == null && gust == null && rain == null

    companion object {
        /**
         * Summarises the readings in [start, end).
         * @param series readings by measurement_id, oldest first.
         * @param start the day's start (inclusive).
         * @param end the day's end (exclusive).
         * @return the summary (fields null where there were no readings).
         */
        fun from(series: Map<String, List<HistoryPoint>>, start: Instant, end: Instant): DayRecord {
            /**
             * Picks one measurement's values within the day.
             * @param id measurement_id.
             * @return the values, in series order.
             */
            fun inDay(id: String) = series[id].orEmpty().filter { !it.date.isBefore(start) && it.date.isBefore(end) }.map { it.value }
            val temps = inDay("4097")
            val rainValues = inDay(RainAccumulation.MEASUREMENT_ID)
            val rain = if (rainValues.isEmpty()) null else {
                val total = rainValues.zipWithNext().sumOf { (a, b) -> max(0.0, b - a) }
                roundHalfAwayFromZero(total * 100) / 100
            }
            return DayRecord(temps.maxOrNull(), temps.minOrNull(), inDay("4191").maxOrNull(), rain)
        }
    }
}

/**
 * One record and the day it was set.
 * @property value raw unit (°C, m/s, mm).
 * @property day "yyyy-MM-dd".
 */
data class RecordEntry(val value: Double, val day: String)

/**
 * What the Records card shows.
 * @property high the highest temperature, or null.
 * @property low the lowest temperature, or null.
 * @property gust the strongest gust, or null.
 * @property wettest the most rain in a day, or null.
 * @property since the earliest day on file, "yyyy-MM-dd", or null.
 * @property dayCount days with data.
 * @property monthHeating month-to-date heating degree days, °C-days.
 * @property monthCooling month-to-date cooling degree days, °C-days.
 */
data class StationRecords(
    val high: RecordEntry?,
    val low: RecordEntry?,
    val gust: RecordEntry?,
    val wettest: RecordEntry?,
    val since: String?,
    val dayCount: Int,
    val monthHeating: Double,
    val monthCooling: Double,
) {
    companion object {
        /**
         * Picks each record from the stored days; ties keep the earliest day. Rainless days can't be "wettest".
         * @param days summaries by "yyyy-MM-dd".
         * @param today today's key, for month-to-date degree days.
         * @return the records.
         */
        fun from(days: Map<String, DayRecord>, today: String): StationRecords {
            var high: RecordEntry? = null
            var low: RecordEntry? = null
            var gust: RecordEntry? = null
            var wettest: RecordEntry? = null
            var heating = 0.0
            var cooling = 0.0
            val dated = days.filterValues { !it.isEmpty }.toSortedMap()
            for ((day, s) in dated) {
                s.tmax?.let { v -> if (high == null || v > high!!.value) high = RecordEntry(v, day) }
                s.tmin?.let { v -> if (low == null || v < low!!.value) low = RecordEntry(v, day) }
                s.gust?.let { v -> if (gust == null || v > gust!!.value) gust = RecordEntry(v, day) }
                s.rain?.let { v -> if (v > 0 && (wettest == null || v > wettest!!.value)) wettest = RecordEntry(v, day) }
                if (day.take(8) == today.take(8) && day <= today && s.tmin != null && s.tmax != null) {
                    val (h, c) = DerivedValues.degreeDays(s.tmin, s.tmax)
                    heating += h
                    cooling += c
                }
            }
            return StationRecords(high, low, gust, wettest, dated.keys.firstOrNull(), dated.size, heating, cooling)
        }
    }
}

/** Where past days' readings come from (SenseCAPClient.fetchSeries; a fake in tests). */
fun interface SeriesSource {
    /**
     * Fetches history for one period.
     * @param start period start (inclusive).
     * @param end period end (exclusive).
     * @return every measurement's readings in [start, end), by measurement_id.
     * @throws Exception as the implementation sees fit when the fetch fails.
     */
    /** Every measurement's readings in [start, end), by measurement_id. */
    suspend fun fetchSeries(start: Instant, end: Instant): Map<String, List<HistoryPoint>>
}

/**
 * The on-device day summaries, one JSON file per device — a port of the Swift `RecordsStore`.
 * @param deviceEUI the station; non-alphanumerics are dropped from the file name.
 * @param directory where the file lives (the app's files dir).
 * @param zone the zone days are counted in (the device's).
 */
class RecordsStore(deviceEUI: String, directory: File, private val zone: ZoneId = ZoneId.systemDefault()) {
    /** The device's records file. */
    private val file: File = File(directory, "records-${deviceEUI.filter { it.isLetterOrDigit() }.ifEmpty { "unknown" }}.json")

    /** Serialises access to [days] and the file. */
    private val mutex = Mutex()

    /** Loaded summaries, or null until first read. */
    private var days: MutableMap<String, DayRecord>? = null

    /**
     * Builds a day key.
     * @param time any moment.
     * @return [time]'s local day as "yyyy-MM-dd".
     */
    /** @return [time]'s local day as "yyyy-MM-dd". */
    fun dayKey(time: Instant): String = time.atZone(zone).toLocalDate().toString()

    /**
     * Loads the file once (an unreadable file counts as empty).
     * @return the in-memory summaries by day key.
     */
    /** Loads the file once (an unreadable file counts as empty). */
    private fun stored(): MutableMap<String, DayRecord> = days ?: (
        runCatching { json.decodeFromString(serializer, file.readText()) }.getOrNull()?.toMutableMap() ?: mutableMapOf()
        ).also { days = it }

    /**
     * Writes the file atomically (temp file + rename); does nothing before the first load.
     * @throws java.io.IOException if the temp file can't be written.
     */
    /** Writes the file atomically (temp file + rename). */
    private fun save() {
        val current = days ?: return
        file.parentFile?.mkdirs()
        val temp = File(file.parentFile, file.name + ".tmp")
        temp.writeText(json.encodeToString(serializer, current))
        temp.renameTo(file)
    }

    /**
     * Lists the days still to be fetched.
     * @param now the current time.
     * @return the starts of the last 90 complete local days that have no summary yet, newest first.
     */
    suspend fun missingDays(now: Instant): List<Instant> = mutex.withLock {
        val stored = withContext(Dispatchers.IO) { stored() }
        val today = now.atZone(zone).toLocalDate()
        (1..HISTORY_DAYS).map { today.minusDays(it.toLong()).atStartOfDay(zone).toInstant() }.filter { stored[dayKey(it)] == null }
    }

    /**
     * Fetches up to 3 missing days (newest first, one request each, stopping at the first failure), saves them, and
     * returns the records including today.
     * @param source where past days come from.
     * @param todaySeries today's readings, from the dashboard's daily summary.
     * @param now the current time.
     * @return the updated records.
     * @throws java.util.concurrent.CancellationException if the coroutine is cancelled.
     * @throws java.io.IOException if saving the file fails.
     */
    suspend fun refresh(source: SeriesSource, todaySeries: Map<String, List<HistoryPoint>>, now: Instant = Instant.now()): StationRecords {
        var added = false
        for (day in missingDays(now).take(BACKFILL_DAYS_PER_REFRESH)) {
            val end = day.atZone(zone).plusDays(1).toInstant()
            val series = try {
                source.fetchSeries(day, end)
            } catch (e: CancellationException) {
                throw e
            } catch (_: Exception) {
                break
            }
            mutex.withLock { withContext(Dispatchers.IO) { stored() }[dayKey(day)] = DayRecord.from(series, day, end) }
            added = true
        }
        if (added) mutex.withLock { withContext(Dispatchers.IO) { save() } }
        return records(todaySeries, now)
    }

    /**
     * The records from stored days plus today's running figures (today isn't saved).
     * @param todaySeries today's readings by measurement_id.
     * @param now the current time.
     * @return the records.
     */
    /** The records from stored days plus today's running figures. */
    suspend fun records(todaySeries: Map<String, List<HistoryPoint>>, now: Instant = Instant.now()): StationRecords {
        val merged = mutex.withLock { withContext(Dispatchers.IO) { stored() }.toMutableMap() }
        val start = now.atZone(zone).toLocalDate().atStartOfDay(zone).toInstant()
        val today = DayRecord.from(todaySeries, start, now.plusSeconds(1))
        if (!today.isEmpty) merged[dayKey(now)] = today
        return StationRecords.from(merged, dayKey(now))
    }

    companion object {
        /** How many past days are kept and backfilled. */
        const val HISTORY_DAYS = 90

        /** Missing days fetched per refresh. */
        const val BACKFILL_DAYS_PER_REFRESH = 3

        /** JSON settings for the records file: fields added later by other versions are ignored. */
        private val json = Json { ignoreUnknownKeys = true }

        /** The file's shape: day key ("yyyy-MM-dd") → that day's summary. */
        private val serializer = MapSerializer(String.serializer(), DayRecord.serializer())

        /** One store per records file, so refreshes share its mutex and in-memory copy. */
        private val stores = HashMap<File, RecordsStore>()

        /**
         * Gets the shared store for a station.
         * @param deviceEUI the station's Device EUI (16 hex characters).
         * @param directory where records files live (the app's files/records).
         * @return the one store for that station's file, created on first use.
         */
        fun forDevice(deviceEUI: String, directory: File): RecordsStore = synchronized(stores) {
            val store = RecordsStore(deviceEUI, directory)
            stores.getOrPut(store.file.absoluteFile) { store }
        }
    }
}
