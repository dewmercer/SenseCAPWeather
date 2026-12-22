// android/app/src/main/java/org/davemercer/sensecapweather/SenseCAPApplication.kt
//
// Purpose:
//   The Application subclass that creates the app-wide credential and settings stores.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather

import android.app.Application
import kotlinx.coroutines.MainScope
import kotlinx.coroutines.flow.drop
import kotlinx.coroutines.launch
import org.davemercer.sensecapweather.models.CredentialsStore
import org.davemercer.sensecapweather.models.SettingsRepository
import org.davemercer.sensecapweather.widget.WidgetUpdater

/**
 * The app process: holds the two app-wide stores every screen, the widget and the Indicator
 * pairing flow share (the Android counterpart of the iOS app's environment objects).
 */
class SenseCAPApplication : Application() {
    /** Saved SenseCAP credentials (Keystore-encrypted). */
    lateinit var credentials: CredentialsStore
        private set

    /** Units, theme, tile order and the other user settings. */
    lateinit var settings: SettingsRepository
        private set

    /** Process-wide work that outlives any screen (main thread; lives as long as the process). */
    private val scope = MainScope()

    /** Creates the stores, and redraws the home-screen widget whenever the units change. */
    override fun onCreate() {
        super.onCreate()
        credentials = CredentialsStore(this)
        settings = SettingsRepository(this)
        scope.launch { settings.units.drop(1).collect { WidgetUpdater.onUnitsChanged(this@SenseCAPApplication, it) } }
    }
}
