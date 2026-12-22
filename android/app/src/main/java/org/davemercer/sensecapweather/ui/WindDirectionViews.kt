// android/app/src/main/java/org/davemercer/sensecapweather/ui/WindDirectionViews.kt
//
// Purpose:
//   The drawing pieces of the Wind Direction history chart: the arrow shape, the speed colour ramp, the
//   compass dial that follows the chart's selection, and the legend under the strip. Port of
//   ios/SenseCAP_Weather/Views/WindDirectionViews.swift.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.size
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.rotate
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.drawText
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import org.davemercer.sensecapweather.R
import org.davemercer.sensecapweather.formatting.ReadingFormatter
import org.davemercer.sensecapweather.formatting.UnitPreferences
import org.davemercer.sensecapweather.models.WindArrowConvention
import org.davemercer.sensecapweather.models.WindArrows
import java.util.Locale
import kotlin.math.cos
import kotlin.math.sin

/** The wind-speed band colours, calm to strong. */
private val SPEED_COLORS = listOf(Color(0xFF009688), Color(0xFF2196F3), Color(0xFFFF9800), Color(0xFFF44336))

/** The colour of an arrow whose speed isn't known. */
private val UNKNOWN_SPEED_COLOR = Color.Gray

/**
 * The colour for a wind speed.
 * @param mps wind speed in m/s, or null if unknown.
 * @return the speed band's colour, or gray when [mps] is null.
 */
fun windSpeedColor(mps: Double?): Color = if (mps == null) UNKNOWN_SPEED_COLOR else SPEED_COLORS[WindArrows.speedBand(mps)]

/**
 * Draws a solid arrow with a notched tail, pointing up before rotation.
 * @param center where the arrow is pivoted and rotated.
 * @param width the arrow's width in px; > 0.
 * @param height the arrow's height in px; > 0.
 * @param rotationDegrees clockwise rotation from straight up.
 * @param color the fill.
 * @param centerYOffset how far the arrow's own middle sits above [center] (px); 0 centres it on the pivot.
 */
fun DrawScope.drawWindArrow(center: Offset, width: Float, height: Float, rotationDegrees: Float, color: Color, centerYOffset: Float = 0f) {
    val top = center.y - centerYOffset - height / 2
    val bottom = center.y - centerYOffset + height / 2
    val path = Path().apply {
        moveTo(center.x, top)
        lineTo(center.x + width / 2, bottom)
        lineTo(center.x, bottom - height * 0.25f)
        lineTo(center.x - width / 2, bottom)
        close()
    }
    rotate(rotationDegrees, center) { drawPath(path, color) }
}

/**
 * A compass dial showing one wind direction (needle) and the few readings before it (fading dots on the rim).
 * @param degrees the needle's bearing (the direction the wind blows FROM), or null for an empty dial.
 * @param trail earlier bearings, oldest first, to dot around the rim, newest the strongest; may be empty.
 * @param color the needle's colour (the wind-speed band colour).
 * @param convention which way the needle points relative to [degrees].
 * @param modifier layout modifier.
 * @param needleScale the needle's size as a fraction of full size, in (0, 1] (see [WindArrows.needleScale]).
 */
@Composable
fun WindCompass(degrees: Double?, trail: List<Double>, color: Color, convention: WindArrowConvention, modifier: Modifier = Modifier, needleScale: Float = 1f) {
    val context = LocalContext.current
    val measurer = rememberTextMeasurer()
    val rim = MaterialTheme.colorScheme.outline
    val north = MaterialTheme.colorScheme.onSurface
    val letters = listOf("N", "E", "S", "W").map { Format.compassPoint(context, it) }
    // The dial grows with the user's font size (up to 1.6x), like the text beside it.
    val dialSize = 92.dp * LocalDensity.current.fontScale.coerceIn(1f, 1.6f)
    Canvas(modifier.size(dialSize)) {
        val radius = size.minDimension / 2 - 1.dp.toPx()
        val c = Offset(size.width / 2, size.height / 2)
        drawCircle(rim, radius, c, style = Stroke(1.dp.toPx()))
        // Ticks every 22.5°, longer at the four cardinal points.
        repeat(16) { tick ->
            val a = Math.toRadians(tick * 22.5)
            val length = if (tick % 4 == 0) radius * 0.14f else radius * 0.07f
            drawLine(
                rim,
                Offset(c.x + sin(a).toFloat() * radius, c.y - cos(a).toFloat() * radius),
                Offset(c.x + sin(a).toFloat() * (radius - length), c.y - cos(a).toFloat() * (radius - length)),
                1.dp.toPx(),
            )
        }
        // N/E/S/W stay upright, nudged inside the ticks.
        letters.forEachIndexed { i, letter ->
            val a = Math.toRadians(i * 90.0)
            val text = measurer.measure(letter, TextStyle(color = if (i == 0) north else rim, fontSize = 10.sp, fontWeight = FontWeight.SemiBold))
            drawText(text, topLeft = Offset(
                c.x + sin(a).toFloat() * radius * 0.66f - text.size.width / 2,
                c.y - cos(a).toFloat() * radius * 0.66f - text.size.height / 2,
            ))
        }
        // The trail: earlier readings as dots on the rim, fading with age.
        trail.forEachIndexed { i, bearing ->
            val a = Math.toRadians(convention.rotation(bearing))
            drawCircle(
                color.copy(alpha = 0.15f + 0.5f * (i + 1) / trail.size),
                radius * 0.05f,
                Offset(c.x + sin(a).toFloat() * radius * 0.86f, c.y - cos(a).toFloat() * radius * 0.86f),
            )
        }
        if (degrees != null) {
            drawWindArrow(c, radius * 0.22f * needleScale, radius * 0.8f * needleScale, convention.rotation(degrees).toFloat(), color, centerYOffset = radius * 0.2f * needleScale)
        }
    }
}

/**
 * The caption under the strip: the four speed-band swatches (in the display unit) and which way the arrows point.
 * @param units the user's display units, for the speed bands' labels.
 * @param convention which way the arrows point.
 */
@Composable
fun WindLegend(units: UnitPreferences, convention: WindArrowConvention) {
    val edges = WindArrows.SPEED_BAND_EDGES_MPS.map { ReadingFormatter.chartValue(WindArrows.SPEED_ID, it, "m/s", units) }
    val unit = edges.first().second
    /**
     * Formats a band edge.
     * @param value speed in the display unit.
     * @return it to two significant digits.
     */
    fun f(value: Double) = String.format(Locale.ROOT, "%.2g", value)
    val labels = listOf("< ${f(edges[0].first)}", "${f(edges[0].first)}–${f(edges[1].first)}", "${f(edges[1].first)}–${f(edges[2].first)}", "≥ ${f(edges[2].first)}")
    Column(horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(2.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(10.dp)) {
            labels.forEachIndexed { band, label ->
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(3.dp)) {
                    Canvas(Modifier.size(8.dp, 12.dp)) {
                        drawWindArrow(Offset(size.width / 2, size.height / 2), 6.dp.toPx(), 11.dp.toPx(), 0f, SPEED_COLORS[band])
                    }
                    Text(label, style = MaterialTheme.typography.labelSmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                }
            }
            Text(unit, style = MaterialTheme.typography.labelSmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
        }
        Text(
            stringResource(if (convention == WindArrowConvention.FROM) R.string.wind_arrows_caption_from else R.string.wind_arrows_caption_to),
            style = MaterialTheme.typography.labelSmall,
            color = MaterialTheme.colorScheme.onSurfaceVariant,
        )
    }
}
