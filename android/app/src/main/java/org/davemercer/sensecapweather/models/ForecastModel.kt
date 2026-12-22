// android/app/src/main/java/org/davemercer/sensecapweather/models/ForecastModel.kt
//
// Purpose:
//   The user's choice of forecast source: Automatic (NWS first, Open-Meteo as fallback) or one specific
//   Open-Meteo weather model. Port of ios/SenseCAP_Weather/Models/ForecastModel.swift.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.models

/**
 * Which weather model supplies forecasts. [AUTOMATIC] keeps the long-standing behaviour (NWS, then
 * Open-Meteo); every other value bypasses NWS and asks Open-Meteo for that model. NWS alerts are
 * unaffected by this choice.
 *
 * @param storageValue the string persisted under [STORAGE_KEY] (shared with the other platforms).
 * @param openMeteoId the value for Open-Meteo's `models` parameter; null for [AUTOMATIC].
 * @param label the proper-name display text (not translated); null for [AUTOMATIC], whose label is a
 *   translated string resource.
 */
enum class ForecastModel(val storageValue: String, val openMeteoId: String?, val label: String?) {
    /** NWS first, Open-Meteo as the fallback. */
    AUTOMATIC("automatic", null, null),

    /** Open-Meteo's own best-match blend for the location. */
    BEST_MATCH("best_match", "best_match", "Open-Meteo Best Match"),

    /** ECMWF IFS. */
    ECMWF("ecmwf_ifs025", "ecmwf_ifs025", "ECMWF IFS"),

    /** NOAA GFS. */
    GFS("gfs_seamless", "gfs_seamless", "NOAA GFS"),

    /** DWD ICON. */
    ICON("icon_seamless", "icon_seamless", "DWD ICON"),

    /** Environment Canada GEM. */
    GEM("gem_seamless", "gem_seamless", "Environment Canada GEM"),

    /** Météo-France. */
    METEO_FRANCE("meteofrance_seamless", "meteofrance_seamless", "Météo-France"),

    /** UK Met Office. */
    UKMO("ukmo_seamless", "ukmo_seamless", "UK Met Office"),

    /** Japan Meteorological Agency. */
    JMA("jma_seamless", "jma_seamless", "JMA");

    companion object {
        /** The SharedPreferences key this choice is stored under; the same key the other platforms use. */
        const val STORAGE_KEY = "forecastModel"

        /**
         * Parses a persisted string.
         * @param value the stored string; may be null, empty, or a model that was since removed.
         * @return the matching model, or [AUTOMATIC] if [value] isn't recognised.
         */
        fun fromStorage(value: String?): ForecastModel = entries.firstOrNull { it.storageValue == value } ?: AUTOMATIC
    }
}
