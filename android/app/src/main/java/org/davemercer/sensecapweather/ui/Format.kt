// android/app/src/main/java/org/davemercer/sensecapweather/ui/Format.kt
//
// Purpose:
//   Date, time, compass and warning text formatting shared by the screens.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.ui

import android.content.Context
import android.text.format.DateUtils
import org.davemercer.sensecapweather.R
import org.davemercer.sensecapweather.models.MeasurementInfo
import org.davemercer.sensecapweather.models.StationWarning
import java.time.Instant
import java.time.LocalDate
import java.time.ZoneId
import java.time.format.DateTimeFormatter
import java.time.format.FormatStyle
import java.time.format.TextStyle
import java.util.Locale

/** Date/time and label formatting shared by the screens, all in the device's zone and locale. */
object Format {
    /**
     * Places an instant in the device's zone.
     * @param instant the moment.
     * @return the zoned date-time.
     */
    private fun zoned(instant: Instant) = instant.atZone(ZoneId.systemDefault())

    /**
     * Medium date and time, e.g. "Dec 11, 2026, 3:04:05 PM".
     * @param instant the moment.
     * @return the text.
     */
    /** e.g. "Dec 11, 2026, 3:04:05 PM". */
    fun dateTimeMedium(instant: Instant): String =
        DateTimeFormatter.ofLocalizedDateTime(FormatStyle.MEDIUM).withLocale(Locale.getDefault()).format(zoned(instant))

    /**
     * Medium date and short time, e.g. "Dec 11, 2026, 3:04 PM".
     * @param instant the moment.
     * @return the text.
     */
    /** e.g. "Dec 11, 2026, 3:04 PM". */
    fun dateShortTime(instant: Instant): String =
        DateTimeFormatter.ofLocalizedDateTime(FormatStyle.MEDIUM, FormatStyle.SHORT).withLocale(Locale.getDefault()).format(zoned(instant))

    /**
     * Short time, e.g. "3:04 PM".
     * @param instant the moment.
     * @return the text.
     */
    /** e.g. "3:04 PM". */
    fun time(instant: Instant): String =
        DateTimeFormatter.ofLocalizedTime(FormatStyle.SHORT).withLocale(Locale.getDefault()).format(zoned(instant))

    /**
     * NWS alert times, e.g. "Thu, Dec 11, 3:04 PM".
     * @param instant the moment.
     * @return the text.
     */
    /** e.g. "Thu, Dec 11, 3:04 PM" — NWS alert times. */
    fun alertTime(instant: Instant): String =
        DateTimeFormatter.ofPattern(android.text.format.DateFormat.getBestDateTimePattern(Locale.getDefault(), "EEEMMMdjmm"))
            .format(zoned(instant))

    /**
     * A skeleton-pattern date, e.g. "EEE" → "Thu", "MMMd" → "Dec 11".
     * @param instant the moment.
     * @param skeleton date-field skeleton.
     * @return the localised text.
     */
    /** A skeleton-pattern date, e.g. "EEE" → "Thu", "MMMd" → "Dec 11". */
    fun pattern(instant: Instant, skeleton: String): String =
        DateTimeFormatter.ofPattern(android.text.format.DateFormat.getBestDateTimePattern(Locale.getDefault(), skeleton))
            .format(zoned(instant))

    /**
     * A record day as a date, e.g. "Dec 11, 2026".
     * @param day "yyyy-MM-dd".
     * @return the localised date, or [day] unchanged when unparseable.
     */
    /** "yyyy-MM-dd" record day → e.g. "Dec 11, 2026". */
    fun recordDay(day: String): String = runCatching {
        DateTimeFormatter.ofLocalizedDate(FormatStyle.MEDIUM).withLocale(Locale.getDefault()).format(LocalDate.parse(day))
    }.getOrDefault(day)

    /**
     * "Today", "Tomorrow", or the weekday in [skeleton] form.
     * @param context for string resources.
     * @param instant the day.
     * @param skeleton pattern for other days.
     * @return the label.
     */
    /** "Today", "Tomorrow", or the weekday in [skeleton] form. */
    fun dayLabel(context: Context, instant: Instant, skeleton: String = "EEE"): String {
        val today = LocalDate.now()
        return when (zoned(instant).toLocalDate()) {
            today -> context.getString(R.string.today)
            today.plusDays(1) -> context.getString(R.string.tomorrow)
            else -> pattern(instant, skeleton)
        }
    }

    /**
     * Whether two instants fall on the same local day.
     * @param a one instant.
     * @param b the other.
     * @return true when the local dates match.
     */
    /** Whether two instants fall on the same local day. */
    fun sameDay(a: Instant, b: Instant): Boolean = zoned(a).toLocalDate() == zoned(b).toLocalDate()

    /**
     * A measurement's translated label.
     * @param context for string resources.
     * @param measurementID SenseCAP measurement_id.
     * @return the label.
     */
    /** A measurement's translated label. */
    fun measurementLabel(context: Context, measurementID: String): String {
        val info = MeasurementInfo.info(measurementID)
        return if (info.labelArg != null) context.getString(info.labelRes, info.labelArg) else context.getString(info.labelRes)
    }

    /**
     * A translated compass point ("NNE" → "NNE"/"NNO" …).
     * @param context for string resources.
     * @param point English compass point.
     * @return the translation; unknown text is returned as-is.
     */
    /** A translated compass point ("NNE" → "NNE"/"NNO" …); unknown text is returned as-is. */
    fun compassPoint(context: Context, point: String): String =
        MeasurementInfo.compassPointRes(point)?.let(context::getString) ?: point

    /**
     * The translated compass point for a bearing.
     * @param context for string resources.
     * @param degrees bearing in degrees.
     * @return the point.
     */
    /** The translated compass point for a bearing. */
    fun compass(context: Context, degrees: Double): String = compassPoint(context, MeasurementInfo.compassLabel(degrees))

    /**
     * The station-health banner's text for one warning (StationHealth.message in Swift).
     * @param context for string resources.
     * @param warning which warning.
     * @param now current time, for "how long ago".
     * @return the text.
     */
    /** The station-health banner's text for one warning (StationHealth.message in Swift). */
    fun warning(context: Context, warning: StationWarning, now: Instant): String = when (warning) {
        is StationWarning.Stale -> {
            val whenText = if (sameDay(warning.since, now)) time(warning.since) else dateShortTime(warning.since)
            val ago = DateUtils.getRelativeTimeSpanString(warning.since.toEpochMilli(), now.toEpochMilli(), DateUtils.MINUTE_IN_MILLIS).toString()
            context.getString(R.string.warning_stale, whenText, ago)
        }
        StationWarning.Offline -> context.getString(R.string.warning_offline)
        is StationWarning.BatteryLow -> warning.percent?.let { context.getString(R.string.warning_battery_percent, it) }
            ?: context.getString(R.string.warning_battery)
    }

    /**
     * The abbreviated weekday name of an instant's local day. Nothing in the app calls it.
     * @param instant the day.
     * @return e.g. "Thu".
     */
    /** The weekday name for day-of-week [index] — unused fallback kept for widget labels. */
    fun weekday(instant: Instant): String = zoned(instant).dayOfWeek.getDisplayName(TextStyle.SHORT, Locale.getDefault())
}
