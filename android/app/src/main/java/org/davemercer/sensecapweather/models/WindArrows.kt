// android/app/src/main/java/org/davemercer/sensecapweather/models/WindArrows.kt
//
// Purpose:
//   The Wind Direction history chart's arrow strip and compass: the user's choice of which way the
//   arrows point, and the maths that turns a long series of direction readings into a few arrows
//   (circular averaging). Port of ios/SenseCAP_Weather/Models/WindArrows.swift.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.models

import java.time.Instant
import kotlin.math.abs
import kotlin.math.atan2
import kotlin.math.cos
import kotlin.math.hypot
import kotlin.math.min
import kotlin.math.sin

/**
 * Which way a wind arrow points: toward where the wind is coming FROM (the meteorological
 * convention — a north wind points up) or where it is going TO.
 *
 * @param storageValue the string persisted under [STORAGE_KEY] (shared with the other platforms).
 */
enum class WindArrowConvention(val storageValue: String) {
    /** The arrow points at the wind's source. The default. */
    FROM("from"),

    /** The arrow points the way the wind is blowing. */
    TO("to");

    /**
     * The clockwise rotation, from straight up, for an arrow drawn pointing up at 0°.
     * @param windDirectionDegrees the reported wind direction, the bearing the wind blows FROM; any finite value.
     * @return degrees in [0, 360): the direction itself for [FROM], the opposite bearing for [TO].
     */
    fun rotation(windDirectionDegrees: Double): Double =
        WindArrows.normalized(if (this == FROM) windDirectionDegrees else windDirectionDegrees + 180)

    companion object {
        /** The SharedPreferences key this choice is stored under; the same key the other platforms use. */
        const val STORAGE_KEY = "windArrowConvention"

        /**
         * Parses a persisted string.
         * @param value the stored string; may be null, empty or garbage.
         * @return the matching convention, or [FROM] if [value] isn't recognised.
         */
        fun fromStorage(value: String?): WindArrowConvention = entries.firstOrNull { it.storageValue == value } ?: FROM
    }
}

/**
 * One arrow on the strip: a stretch of the history boiled down to a single direction.
 * @property id the arrow's position in the strip.
 * @property date the middle of the stretch of time this arrow summarises.
 * @property degrees the circular mean of the stretch's directions, in [0, 360) — the bearing the wind blew FROM.
 * @property speedMPS the mean wind speed over the stretch in m/s, or null when no speed readings fell in it.
 */
data class WindArrow(val id: Int, val date: Instant, val degrees: Double, val speedMPS: Double?)

/** Pure helpers behind the Wind Direction chart (no UI, so they're unit-tested). */
object WindArrows {
    /** Wind Direction's SenseCAP measurement ID. */
    const val DIRECTION_ID = "4104"

    /** Wind Speed's SenseCAP measurement ID (colours the arrows). */
    const val SPEED_ID = "4105"

    /** Speed band edges in m/s used to colour arrows: below the first is calm, then light, moderate, strong. Ascending. */
    val SPEED_BAND_EDGES_MPS = listOf(1.5, 5.5, 10.8)

    /**
     * Wraps any bearing into [0, 360).
     * @param degrees any finite angle in degrees, negative included.
     * @return the equivalent bearing in [0, 360).
     */
    fun normalized(degrees: Double): Double {
        val wrapped = degrees % 360
        return if (wrapped < 0) wrapped + 360 else wrapped
    }

    /**
     * The average of several bearings, treating them as angles (so 350° and 10° average to 0°, not 180°).
     * @param degrees bearings in degrees; any finite values.
     * @return the mean bearing in [0, 360), or null if [degrees] is empty or the bearings cancel out exactly (e.g. 0° and 180°).
     */
    fun circularMean(degrees: List<Double>): Double? {
        if (degrees.isEmpty()) return null
        val x = degrees.sumOf { cos(Math.toRadians(it)) }
        val y = degrees.sumOf { sin(Math.toRadians(it)) }
        if (hypot(x, y) <= 1e-9) return null
        return normalized(Math.toDegrees(atan2(y, x)))
    }

    /** The wind speed in m/s at which the compass needle reaches full size; faster winds stay full size. Must be > 0. */
    const val NEEDLE_FULL_SIZE_MPS = 8.0

    /** The needle's size, as a fraction of full size, when no wind speed is known. In (0, 1]. */
    const val NEEDLE_UNKNOWN_SPEED_SCALE = 0.8

    /** The needle's size, as a fraction of full size, when the wind is calm. In (0, 1). */
    const val NEEDLE_MINIMUM_SCALE = 0.6

    /**
     * How big the compass needle is drawn for a wind speed: linear from [NEEDLE_MINIMUM_SCALE] (calm) to 1 at [NEEDLE_FULL_SIZE_MPS].
     * @param mps wind speed in m/s, or null if unknown; negatives count as calm.
     * @return a scale in [NEEDLE_MINIMUM_SCALE, 1], or [NEEDLE_UNKNOWN_SPEED_SCALE] when [mps] is null.
     */
    fun needleScale(mps: Double?): Double {
        if (mps == null) return NEEDLE_UNKNOWN_SPEED_SCALE
        val fraction = (mps / NEEDLE_FULL_SIZE_MPS).coerceIn(0.0, 1.0)
        return NEEDLE_MINIMUM_SCALE + (1 - NEEDLE_MINIMUM_SCALE) * fraction
    }

    /**
     * Which speed band a wind speed falls in.
     * @param mps wind speed in m/s; any value (negatives count as calm).
     * @return 0 (calm) up to `SPEED_BAND_EDGES_MPS.size` (strong).
     */
    fun speedBand(mps: Double): Int = SPEED_BAND_EDGES_MPS.count { mps >= it }

    /**
     * Boils a direction series (and, optionally, its wind-speed series) down to about [targetCount]
     * arrows. The window is cut into equal time buckets; each non-empty bucket becomes one arrow at
     * the bucket's middle, pointing along the circular mean of its directions, carrying the mean
     * speed of the speed readings in the same bucket.
     *
     * @param directions direction readings (degrees); any order.
     * @param speeds wind-speed readings in m/s; any order, may be empty.
     * @param start window start; readings outside [start, end] are ignored.
     * @param end window end.
     * @param targetCount how many buckets to cut the window into; values below 1 are treated as 1.
     * @return arrows in time order; empty if no direction falls in the window.
     */
    fun arrows(directions: List<HistoryPoint>, speeds: List<HistoryPoint>, start: Instant, end: Instant, targetCount: Int): List<WindArrow> {
        val buckets = maxOf(targetCount, 1)
        val startMs = start.toEpochMilli()
        val span = maxOf((end.toEpochMilli() - startMs) / 1000.0, 1.0)
        val width = span / buckets

        /**
         * Which bucket a date belongs to; the window's final instant belongs to the last bucket.
         * @param date a time within [start, end].
         * @return the bucket index, 0 until the bucket count.
         */
        /** Which bucket a date belongs to; the window's final instant belongs to the last bucket. */
        fun indexOf(date: Instant): Int = min(((date.toEpochMilli() - startMs) / 1000.0 / width).toInt(), buckets - 1)

        val directionBuckets = List(buckets) { mutableListOf<Double>() }
        val speedBuckets = List(buckets) { mutableListOf<Double>() }
        directions.filter { it.date in start..end }.forEach { directionBuckets[indexOf(it.date)].add(it.value) }
        speeds.filter { it.date in start..end }.forEach { speedBuckets[indexOf(it.date)].add(it.value) }

        return directionBuckets.mapIndexedNotNull { offset, values ->
            val mean = circularMean(values) ?: values.firstOrNull()?.let(::normalized) ?: return@mapIndexedNotNull null
            val speed = speedBuckets[offset].takeIf { it.isNotEmpty() }?.average()
            WindArrow(offset, start.plusMillis(((offset + 0.5) * width * 1000).toLong()), mean, speed)
        }
    }

    /**
     * The reading closest in time to a date.
     * @param points readings to search; any order.
     * @param date the target time.
     * @return the nearest point, or null if [points] is empty.
     */
    fun nearest(points: List<HistoryPoint>, date: Instant): HistoryPoint? =
        points.minByOrNull { abs(it.date.epochSecond - date.epochSecond) + abs(it.date.nano - date.nano) / 1e9 }
}
