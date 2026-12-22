// android/app/src/main/java/org/davemercer/sensecapweather/models/Settings.kt
//
// Purpose:
//   The appearance setting and the repository that persists and publishes every user setting.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.models

import android.content.Context
import android.content.SharedPreferences
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import org.davemercer.sensecapweather.formatting.PressureUnit
import org.davemercer.sensecapweather.formatting.RainUnit
import org.davemercer.sensecapweather.formatting.SpeedUnit
import org.davemercer.sensecapweather.formatting.TemperatureUnit
import org.davemercer.sensecapweather.formatting.UnitPreferenceKeys
import org.davemercer.sensecapweather.formatting.UnitPreferences

/**
 * Light / Dark / follow the system — port of ios/SenseCAP_Weather/Models/AppTheme.swift.
 * @property storageValue the stored string.
 */
/** Light / Dark / follow the system — port of ios/SenseCAP_Weather/Models/AppTheme.swift. */
enum class AppTheme(val storageValue: String) {
    LIGHT("light"), DARK("dark"), SYSTEM("system");

    companion object {
        /**
         * Looks a stored theme back up.
         * @param value a [storageValue], or null/unknown.
         * @return the stored theme, else SYSTEM.
         */
        /** @return the stored theme, else SYSTEM. */
        fun fromStorage(value: String?): AppTheme = entries.firstOrNull { it.storageValue == value } ?: SYSTEM
    }
}

/**
 * The app's settings, persisted in SharedPreferences under the same key names the iOS app's `@AppStorage` uses, and
 * published as StateFlows so every screen re-renders on a change (a unit change re-formats tiles and charts without
 * re-fetching).
 * @param context any context.
 */
class SettingsRepository(context: Context) {
    /** The "settings" preferences file. */
    private val prefs: SharedPreferences = context.applicationContext.getSharedPreferences("settings", Context.MODE_PRIVATE)

    /** Backing state of [theme]. */
    private val _theme = MutableStateFlow(AppTheme.fromStorage(prefs.getString(KEY_THEME, null)))
    /** Backing state of [units]. */
    private val _units = MutableStateFlow(readUnits())
    /** Backing state of [tileOrder]. */
    private val _tileOrder = MutableStateFlow(TileOrder.decode(prefs.getString(TileOrder.STORAGE_KEY, "") ?: ""))
    /** Backing state of [hiddenTiles]. */
    private val _hiddenTiles = MutableStateFlow(TileOrder.decode(prefs.getString(TileOrder.HIDDEN_STORAGE_KEY, "") ?: ""))
    /** Backing state of [windRoseRange]. */
    private val _windRoseRange = MutableStateFlow(HistoryRange.fromStorage(prefs.getString(KEY_WIND_ROSE_RANGE, null)))
    /** Backing state of [forecastModel]. */
    private val _forecastModel = MutableStateFlow(ForecastModel.fromStorage(prefs.getString(ForecastModel.STORAGE_KEY, null)))
    /** Backing state of [windArrowConvention]. */
    private val _windArrowConvention = MutableStateFlow(WindArrowConvention.fromStorage(prefs.getString(WindArrowConvention.STORAGE_KEY, null)))
    /** Backing state of [hasSeenSetupGuide]. */
    private val _seenGuide = MutableStateFlow(prefs.getBoolean(KEY_SEEN_GUIDE, false))

    /** Light/Dark/System. */
    val theme: StateFlow<AppTheme> = _theme

    /** Which weather model supplies forecasts (Automatic = NWS, then Open-Meteo). */
    val forecastModel: StateFlow<ForecastModel> = _forecastModel

    /** Which way the Wind Direction chart's arrows and compass needle point (from the source by default). */
    val windArrowConvention: StateFlow<WindArrowConvention> = _windArrowConvention

    /** Display units. */
    val units: StateFlow<UnitPreferences> = _units

    /** Saved tile order (tile IDs). */
    val tileOrder: StateFlow<List<String>> = _tileOrder

    /** Hidden tile IDs. */
    val hiddenTiles: StateFlow<List<String>> = _hiddenTiles

    /** The Wind Rose card's remembered range. */
    val windRoseRange: StateFlow<HistoryRange> = _windRoseRange

    /** Whether the first-run setup guide has been dismissed. */
    val hasSeenSetupGuide: StateFlow<Boolean> = _seenGuide

    /**
     * Reads the three unit choices and the rain unit.
     * @return the stored units, defaults where unset.
     */
    /** Reads the three unit choices. */
    private fun readUnits() = UnitPreferences(
        TemperatureUnit.fromStorage(prefs.getString(UnitPreferenceKeys.TEMPERATURE, null)),
        PressureUnit.fromStorage(prefs.getString(UnitPreferenceKeys.PRESSURE, null)),
        SpeedUnit.fromStorage(prefs.getString(UnitPreferenceKeys.SPEED, null)),
        RainUnit.fromStorage(prefs.getString(UnitPreferenceKeys.RAIN, null)),
    )

    /**
     * Saves and publishes the appearance.
     * @param theme light, dark or follow the system.
     */
    /** Saves and publishes the appearance. @param theme light, dark or follow the system. */
    fun setTheme(theme: AppTheme) {
        prefs.edit().putString(KEY_THEME, theme.storageValue).apply()
        _theme.value = theme
    }

    /**
     * Saves and publishes the temperature unit.
     * @param unit °C or °F.
     */
    /** Saves and publishes the temperature unit. @param unit °C or °F. */
    fun setTemperatureUnit(unit: TemperatureUnit) {
        prefs.edit().putString(UnitPreferenceKeys.TEMPERATURE, unit.storageValue).apply()
        _units.value = _units.value.copy(temperature = unit)
    }

    /**
     * Saves and publishes the pressure unit.
     * @param unit hPa, inHg or mmHg.
     */
    /** Saves and publishes the pressure unit. @param unit hPa, inHg or mmHg. */
    fun setPressureUnit(unit: PressureUnit) {
        prefs.edit().putString(UnitPreferenceKeys.PRESSURE, unit.storageValue).apply()
        _units.value = _units.value.copy(pressure = unit)
    }

    /**
     * Saves and publishes the wind-speed unit.
     * @param unit m/s, km/h, mph, knots or smoots per fortnight.
     */
    /** Saves and publishes the wind-speed unit. @param unit m/s, km/h, mph, knots or smoots per fortnight. */
    fun setSpeedUnit(unit: SpeedUnit) {
        prefs.edit().putString(UnitPreferenceKeys.SPEED, unit.storageValue).apply()
        _units.value = _units.value.copy(speed = unit)
    }

    /**
     * Saves and publishes the rain unit.
     * @param unit mm, inches or smoots.
     */
    /** Saves and publishes the rain unit. @param unit mm, inches or smoots. */
    fun setRainUnit(unit: RainUnit) {
        prefs.edit().putString(UnitPreferenceKeys.RAIN, unit.storageValue).apply()
        _units.value = _units.value.copy(rain = unit)
    }

    /**
     * Saves the forecast source; open forecast screens reload because they collect [forecastModel].
     * @param model the model to use from now on.
     */
    fun setForecastModel(model: ForecastModel) {
        prefs.edit().putString(ForecastModel.STORAGE_KEY, model.storageValue).apply()
        _forecastModel.value = model
    }

    /**
     * Saves the wind-arrow convention; an open Wind Direction chart redraws because it collects [windArrowConvention].
     * @param convention where the arrows point: the wind's source or its destination.
     */
    fun setWindArrowConvention(convention: WindArrowConvention) {
        prefs.edit().putString(WindArrowConvention.STORAGE_KEY, convention.storageValue).apply()
        _windArrowConvention.value = convention
    }

    /**
     * Saves and publishes the tile order.
     * @param ids measurement IDs (plus the Air Quality ID) in display order; empty means the default order.
     */
    fun setTileOrder(ids: List<String>) {
        prefs.edit().putString(TileOrder.STORAGE_KEY, TileOrder.encode(ids)).apply()
        _tileOrder.value = ids
    }

    /**
     * Saves and publishes the switched-off tiles.
     * @param ids measurement IDs not to show; empty shows every tile.
     */
    /** Saves and publishes the switched-off tiles. @param ids measurement IDs not to show; empty shows every tile. */
    fun setHiddenTiles(ids: List<String>) {
        prefs.edit().putString(TileOrder.HIDDEN_STORAGE_KEY, TileOrder.encode(ids)).apply()
        _hiddenTiles.value = ids
    }

    /** Settings → Tile Order → Reset to Default: default order, every tile shown. */
    fun resetTiles() {
        setTileOrder(emptyList())
        setHiddenTiles(emptyList())
    }

    /**
     * Saves and publishes the Wind Rose card's range.
     * @param range 24 hours, 7 days or 30 days.
     */
    /** Saves and publishes the Wind Rose card's range. @param range 24 hours, 7 days or 30 days. */
    fun setWindRoseRange(range: HistoryRange) {
        prefs.edit().putString(KEY_WIND_ROSE_RANGE, range.storageValue).apply()
        _windRoseRange.value = range
    }

    /** Records that the first-launch setup guide has been read, so onboarding goes straight to the form. */
    fun setSeenSetupGuide() {
        prefs.edit().putBoolean(KEY_SEEN_GUIDE, true).apply()
        _seenGuide.value = true
    }

    private companion object {
        /** Key of the appearance (an [AppTheme] storage value); same name as the iOS `@AppStorage` key. */
        const val KEY_THEME = "appTheme"

        /** Key of the Wind Rose range (a [HistoryRange] storage value); same name as on iOS. */
        const val KEY_WIND_ROSE_RANGE = "windRoseRange"

        /** Key of the "setup guide read" flag (Boolean, false until onboarding's Continue); same name as on iOS. */
        const val KEY_SEEN_GUIDE = "hasSeenSetupGuide"
    }
}
