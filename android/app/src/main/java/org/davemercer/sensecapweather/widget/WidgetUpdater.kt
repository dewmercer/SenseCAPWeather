// android/app/src/main/java/org/davemercer/sensecapweather/widget/WidgetUpdater.kt
//
// Purpose:
//   Keeps the home-screen widget up to date from events in the app.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.widget

import android.content.Context
import androidx.glance.appwidget.GlanceAppWidgetManager
import androidx.glance.appwidget.updateAll
import org.davemercer.sensecapweather.formatting.UnitPreferences
import org.davemercer.sensecapweather.models.DevicePosition
import org.davemercer.sensecapweather.models.Reading

/** Keeps the home-screen widget in step with the app (iOS: WidgetConfigStore + reloadAllTimelines). */
object WidgetUpdater {
    /**
     * Checks for placed widgets.
     * @param context any context.
     * @return whether any widget is on a home screen.
     */
    /** @return whether any widget is on a home screen. */
    private suspend fun hasWidgets(context: Context) =
        GlanceAppWidgetManager(context).getGlanceIds(WeatherWidget::class.java).isNotEmpty()

    /**
     * After every dashboard refresh: remember the position and hand the widget the readings the dashboard just
     * fetched, so the widget needs no SenseCAP requests of its own while the app is open.
     * @param context any context.
     * @param readings the dashboard's latest readings; empty (that fetch failed) leaves the widget as it is.
     * @param units the display units chosen in Settings.
     * @param position the station position, or null when unknown (the saved one is kept).
     */
    suspend fun onDashboardRefreshed(context: Context, readings: List<Reading>, units: UnitPreferences, position: DevicePosition?) {
        position?.let { WidgetStore.savePosition(context, it) }
        if (readings.isEmpty() || !hasWidgets(context)) return
        WidgetRefreshWorker.schedule(context)
        WidgetStore.saveEntry(context, WidgetEntry.fromReadings(readings, units))
        WeatherWidget().updateAll(context)
    }

    /**
     * After a units change in Settings: redraw the cached readings in the new units at once.
     * @param context any context.
     * @param units the newly chosen display units.
     */
    suspend fun onUnitsChanged(context: Context, units: UnitPreferences) {
        val entry = WidgetStore.entries(context).value ?: return
        WidgetStore.saveEntry(context, entry.copy(units = units))
        if (hasWidgets(context)) WeatherWidget().updateAll(context)
    }

    /**
     * After a credentials reset: forget the cached readings and show the set-up prompt.
     * @param context any context.
     */
    /** After a credentials reset: forget the cached readings and show the set-up prompt. */
    fun onCredentialsCleared(context: Context) {
        WidgetStore.clear(context)
        WidgetRefreshWorker.refreshNow(context)
    }
}
