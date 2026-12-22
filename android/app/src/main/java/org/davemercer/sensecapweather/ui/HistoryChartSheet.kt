// android/app/src/main/java/org/davemercer/sensecapweather/ui/HistoryChartSheet.kt
//
// Purpose:
//   The history chart bottom sheet for a measurement or Air Quality: range picker, zoom, min/max, rain
//   total and wind compass.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.ui

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.ArrowDownward
import androidx.compose.material.icons.filled.ArrowUpward
import androidx.compose.material.icons.filled.Refresh
import androidx.compose.material.icons.filled.Warning
import androidx.compose.material.icons.filled.WaterDrop
import androidx.compose.material.icons.filled.ZoomIn
import androidx.compose.material.icons.filled.ZoomOut
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.FilledTonalIconButton
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.ModalBottomSheet
import androidx.compose.material3.rememberModalBottomSheetState
import androidx.compose.material3.SegmentedButton
import androidx.compose.material3.SegmentedButtonDefaults
import androidx.compose.material3.SingleChoiceSegmentedButtonRow
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import org.davemercer.sensecapweather.R
import org.davemercer.sensecapweather.SenseCAPApplication
import org.davemercer.sensecapweather.formatting.ReadingFormatter
import org.davemercer.sensecapweather.models.DevicePosition
import org.davemercer.sensecapweather.models.HistoryPoint
import org.davemercer.sensecapweather.models.HistoryRange
import org.davemercer.sensecapweather.models.MeasurementInfo
import org.davemercer.sensecapweather.models.RainAccumulation
import org.davemercer.sensecapweather.models.WindArrows
import org.davemercer.sensecapweather.networking.AirQualityClient
import org.davemercer.sensecapweather.networking.SenseCAPClient
import java.time.Instant
import java.util.Locale
import kotlin.coroutines.cancellation.CancellationException

/** What a history chart plots. */
/** What a history chart plots. */
sealed class ChartSource {
    /**
     * A SenseCAP measurement.
     * @property measurementID its measurement_id.
     */
    /** A SenseCAP measurement. */
    data class SenseCAP(val measurementID: String) : ChartSource()

    /**
     * Open-Meteo US AQI at the station's position.
     * @property position the station's position.
     */
    /** Open-Meteo US AQI at the station's position. */
    data class AirQuality(val position: DevicePosition) : ChartSource()
}

/**
 * Measurements whose y axis gets 10% padding instead of fitting tightly (temperature "4097", barometric pressure
 * "4101").
 */
/** Measurements whose y axis gets 10% padding instead of fitting tightly (temperature, light). */
private val PADDED_Y_AXIS_IDS = setOf("4097", "4101")

/**
 * A tile's history in a bottom sheet (HistoryChartView.swift): 24 h / 1 week / 1 month, min/max of what's visible,
 * zoom controls, and for Rain Accumulation the trailing-24h series plus a "Total for period shown" measured from the
 * raw readings.
 * @param source what to plot.
 * @param label the sheet's title.
 * @param onDismiss closes the sheet.
 */
@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun HistoryChartSheet(source: ChartSource, label: String, onDismiss: () -> Unit) {
    val context = LocalContext.current
    val app = context.applicationContext as SenseCAPApplication
    val units by app.settings.units.collectAsStateWithLifecycle()
    var range by remember { mutableStateOf(HistoryRange.DAY) }
    var points by remember { mutableStateOf<List<HistoryPoint>>(emptyList()) }
    var rawRain by remember { mutableStateOf<List<HistoryPoint>>(emptyList()) }
    // Wind Direction only: Wind Speed readings (m/s) that colour the arrows; empty if unavailable.
    var windSpeeds by remember { mutableStateOf<List<HistoryPoint>>(emptyList()) }
    val convention by app.settings.windArrowConvention.collectAsStateWithLifecycle()
    var loading by remember { mutableStateOf(false) }
    var error by remember { mutableStateOf<String?>(null) }
    var viewport by remember { mutableStateOf<ChartViewport?>(null) }
    var selected by remember { mutableStateOf<HistoryPoint?>(null) }
    val measurementID = (source as? ChartSource.SenseCAP)?.measurementID
    val isRain = measurementID == RainAccumulation.MEASUREMENT_ID
    val isWind = measurementID == WindArrows.DIRECTION_ID

    LaunchedEffect(range) {
        loading = true
        try {
            when (source) {
                is ChartSource.SenseCAP -> {
                    val client = app.credentials.credentials.value?.let { SenseCAPClient(it) } ?: return@LaunchedEffect
                    if (isRain) {
                        val raw = client.fetchHistory(source.measurementID, range, RainAccumulation.TRAILING_WINDOW_SECONDS)
                        points = RainAccumulation.trailingTotals(raw, displayStart = Instant.now().minusSeconds(range.spanSeconds))
                        rawRain = raw
                        windSpeeds = emptyList()
                    } else {
                        points = client.fetchHistory(source.measurementID, range)
                        rawRain = emptyList()
                        // Wind speed only colours the arrows, so a failure here leaves them gray.
                        windSpeeds = if (isWind) {
                            try {
                                client.fetchHistory(WindArrows.SPEED_ID, range)
                            } catch (e: CancellationException) {
                                throw e
                            } catch (e: Exception) {
                                emptyList()
                            }
                        } else emptyList()
                    }
                }
                is ChartSource.AirQuality -> {
                    points = AirQualityClient().fetchHistory(source.position.latitude, source.position.longitude, range)
                    rawRain = emptyList()
                    windSpeeds = emptyList()
                }
            }
            error = null
            selected = null
            viewport = points.firstOrNull()?.let { first ->
                val start = first.date.epochSecond.toDouble()
                ChartViewport(start, maxOf(points.last().date.epochSecond.toDouble(), start + 60))
            }
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            error = errorMessage(context, e, Service.OPEN_METEO)
        } finally {
            loading = false
        }
    }

    val converted = if (measurementID == null) points else points.map {
        HistoryPoint(it.date, ReadingFormatter.chartValue(measurementID, it.value, "", units).first)
    }
    val unit = if (measurementID == null) stringResource(R.string.aqi_unit)
    else ReadingFormatter.chartValue(measurementID, 0.0, MeasurementInfo.info(measurementID).unit, units).second
    /**
     * The chart's one value format, used for Min/Max, the rain total and the selected point.
     * @param value a value already in the display unit.
     * @return it with the rain unit's decimals for rain (else ReadingFormatter.formatValue) and the unit.
     */
    fun format(value: Double): String {
        val number = if (measurementID == "4113" || isRain) units.rain.number(value) else ReadingFormatter.formatValue(value)
        return if (unit.isEmpty()) number else "$number $unit"
    }
    val vp = viewport
    val visible = vp?.visible?.let { (a, b) -> converted.filter { it.date.epochSecond.toDouble() in a..b } }.orEmpty()
    val yDomain: Pair<Double, Double>? = when {
        isRain -> 0.0 to (converted.maxOfOrNull { it.value }?.takeIf { it > 0 }?.times(1.1) ?: 1.0)
        measurementID in PADDED_Y_AXIS_IDS && converted.isNotEmpty() -> {
            var lo = converted.minOf { it.value }
            var hi = converted.maxOf { it.value }
            if (lo == hi) { lo -= 1; hi += 1 }
            val pad = (hi - lo) * 0.1
            (lo - pad) to (hi + pad)
        }
        else -> null
    }
    /**
     * Wind Direction only: the Wind Speed reading (m/s) taken within ten minutes of a time.
     * @param date the time to look near.
     * @return the nearest speed, or null if none is that close.
     */
    fun speedNear(date: Instant): Double? =
        WindArrows.nearest(windSpeeds, date)?.takeIf { kotlin.math.abs(it.date.epochSecond - date.epochSecond) <= 10 * 60 }?.value

    /**
     * Wind Direction only: "NNE 25°", plus " · 8.0 mph" when a speed reading is available.
     * @param point a direction reading (degrees).
     * @return the compass point, bearing and, if known, wind speed in the display unit.
     */
    fun windDescription(point: HistoryPoint): String {
        val text = "${Format.compass(context, point.value)} ${Math.round(point.value)}°"
        val speed = speedNear(point.date)?.let { ReadingFormatter.chartValue(WindArrows.SPEED_ID, it, "m/s", units) }
        return if (speed == null) text else "$text · ${String.format(Locale.ROOT, "%.1f", speed.first)} ${speed.second}"
    }
    val span = vp?.zoomSpan ?: range.spanSeconds.toDouble()
    val xSkeleton = when {
        span <= 36 * 3600 -> "jm"
        span <= 10 * 86400 -> "EEEd"
        else -> "MMMd"
    }

    ModalBottomSheet(onDismissRequest = onDismiss, sheetState = rememberModalBottomSheetState(skipPartiallyExpanded = true)) {
        Column(Modifier.fillMaxWidth().padding(horizontal = 16.dp).padding(bottom = 24.dp), verticalArrangement = Arrangement.spacedBy(16.dp)) {
            Text(label, style = MaterialTheme.typography.titleMedium, modifier = Modifier.align(Alignment.CenterHorizontally))
            SingleChoiceSegmentedButtonRow(Modifier.fillMaxWidth()) {
                HistoryRange.entries.forEachIndexed { i, r ->
                    SegmentedButton(range == r, { range = r }, SegmentedButtonDefaults.itemShape(i, HistoryRange.entries.size)) {
                        Text(stringResource(r.labelRes))
                    }
                }
            }
            Box(Modifier.fillMaxWidth().height(340.dp), contentAlignment = Alignment.Center) {
                val err = error
                when {
                    loading && points.isEmpty() -> CircularProgressIndicator()
                    err != null -> Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                        Icon(Icons.Filled.Warning, null, tint = MaterialTheme.colorScheme.error)
                        Text(err, color = MaterialTheme.colorScheme.error, style = MaterialTheme.typography.bodySmall)
                    }
                    points.isEmpty() || vp == null -> Caption(stringResource(R.string.no_data_for_range))
                    else -> Column(Modifier.alpha(if (loading) 0.4f else 1f), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                        if (isWind) {
                            // A bearing's min/max is meaningless, so the compass takes Min/Max's place.
                            val shown = selected ?: visible.lastOrNull() ?: converted.last()
                            val trailFrom = shown.date.epochSecond - vp.visibleSpan / 4
                            val earlier = converted.filter { it.date.epochSecond >= trailFrom && it.date < shown.date }
                            val trail = if (earlier.size > 10) List(10) { earlier[Math.round(it * (earlier.size - 1) / 9.0).toInt()] } else earlier
                            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(16.dp)) {
                                WindCompass(
                                    shown.value, trail.map { it.value }, windSpeedColor(speedNear(shown.date)), convention,
                                    needleScale = WindArrows.needleScale(speedNear(shown.date)).toFloat(),
                                )
                                Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                                    Text(windDescription(shown), style = MaterialTheme.typography.titleSmall, fontWeight = FontWeight.SemiBold)
                                    Caption(Format.dateShortTime(shown.date))
                                    Row {
                                        FilledTonalIconButton({ viewport = vp.zoomed(vp.visibleSpan / 2) }, enabled = vp.canZoomIn) {
                                            Icon(Icons.Filled.ZoomIn, stringResource(R.string.zoom_in))
                                        }
                                        FilledTonalIconButton({ viewport = vp.zoomed(vp.visibleSpan * 2) }, enabled = vp.isZoomed) {
                                            Icon(Icons.Filled.ZoomOut, stringResource(R.string.zoom_out))
                                        }
                                        FilledTonalIconButton({ viewport = vp.reset() }, enabled = vp.isZoomed) {
                                            Icon(Icons.Filled.Refresh, stringResource(R.string.reset_zoom))
                                        }
                                    }
                                }
                            }
                        } else Row(verticalAlignment = Alignment.CenterVertically) {
                            Extreme(stringResource(R.string.min), visible.minOfOrNull { it.value }?.let(::format), Icons.Filled.ArrowDownward)
                            Row(Modifier.weight(1f), horizontalArrangement = Arrangement.Center) {
                                FilledTonalIconButton({ viewport = vp.zoomed(vp.visibleSpan / 2) }, enabled = vp.canZoomIn) {
                                    Icon(Icons.Filled.ZoomIn, stringResource(R.string.zoom_in))
                                }
                                FilledTonalIconButton({ viewport = vp.zoomed(vp.visibleSpan * 2) }, enabled = vp.isZoomed) {
                                    Icon(Icons.Filled.ZoomOut, stringResource(R.string.zoom_out))
                                }
                                FilledTonalIconButton({ viewport = vp.reset() }, enabled = vp.isZoomed) {
                                    Icon(Icons.Filled.Refresh, stringResource(R.string.reset_zoom))
                                }
                            }
                            Extreme(stringResource(R.string.max), visible.maxOfOrNull { it.value }?.let(::format), Icons.Filled.ArrowUpward)
                        }
                        if (isRain) {
                            val (a, b) = vp.visible
                            val total = RainAccumulation.total(rawRain, Instant.ofEpochSecond(a.toLong()), Instant.ofEpochSecond(b.toLong()))
                                ?.let { ReadingFormatter.chartValue(RainAccumulation.MEASUREMENT_ID, it, "", units).first }
                            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                                SmallIconText(Icons.Filled.WaterDrop, stringResource(R.string.total_for_period_shown))
                                Text(total?.let(::format) ?: "—", style = MaterialTheme.typography.titleSmall)
                            }
                        }
                        if (!isWind) selected?.let {
                            Caption("${Format.dateShortTime(it.date)} · ${format(it.value)}") // same formatting as Min/Max
                        }
                        LineChart(
                            converted, vp, yDomain,
                            xLabel = { Format.pattern(it, xSkeleton) },
                            onViewportChange = { viewport = it },
                            onSelect = { selected = it },
                            selected = selected?.let { s -> converted.firstOrNull { it.date == s.date } },
                            modifier = Modifier.fillMaxWidth().weight(1f),
                            // Arrows are bucketed over the whole range so they stay put while scrolling and
                            // only thin out or fill in as the zoom changes (about 24 across the window).
                            windStrip = if (isWind) {
                                val count = Math.ceil(vp.fullSpan / vp.visibleSpan * 24).toInt()
                                WindStrip(
                                    WindArrows.arrows(points, windSpeeds, Instant.ofEpochSecond(vp.fullStart.toLong()), Instant.ofEpochSecond(vp.fullEnd.toLong()), count),
                                    convention,
                                )
                            } else null,
                        )
                        if (isWind) WindLegend(units, convention)
                    }
                }
            }
        }
    }
}

/**
 * "↓ Min / value" or "↑ Max / value".
 * @param title "Min" or "Max" text.
 * @param value formatted value, or null for a dash.
 * @param icon the arrow.
 */
/** "↓ Min / value" or "↑ Max / value". */
@Composable
private fun Extreme(title: String, value: String?, icon: androidx.compose.ui.graphics.vector.ImageVector) {
    Column(verticalArrangement = Arrangement.spacedBy(2.dp)) {
        SmallIconText(icon, title)
        Text(value ?: "—", style = MaterialTheme.typography.titleSmall, fontWeight = FontWeight.SemiBold, maxLines = 1)
    }
}

