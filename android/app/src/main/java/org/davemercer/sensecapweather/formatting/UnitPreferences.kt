// android/app/src/main/java/org/davemercer/sensecapweather/formatting/UnitPreferences.kt
//
// Purpose:
//   The user-selectable temperature, pressure, wind-speed and rain units, their settings keys, and the
//   bundle of chosen units.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.formatting

import androidx.annotation.StringRes
import org.davemercer.sensecapweather.R
import java.util.Locale

/**
 * The user-selectable temperature units, a port of the enum in ios/SenseCAP_Weather/Formatting/UnitPreferences.swift
 * (the other unit enums below follow the same pattern).
 * @property storageValue the Swift enum's raw value, so stored settings use the same strings on every platform.
 * @property labelRes string resource of the picker label.
 * @property symbol the short suffix after a value.
 */
enum class TemperatureUnit(val storageValue: String, @StringRes val labelRes: Int, val symbol: String) {
    CELSIUS("celsius", R.string.unit_celsius, "°C"),
    FAHRENHEIT("fahrenheit", R.string.unit_fahrenheit, "°F");

    /**
     * Converts SenseCAP's raw Celsius to this unit.
     * @param celsius temperature in °C.
     * @return the value in this unit (°F rounded to 0.1).
     */
    fun convert(celsius: Double): Double = when (this) {
        CELSIUS -> celsius
        FAHRENHEIT -> UnitConversion.celsiusToFahrenheit(celsius)
    }

    companion object {
        /**
         * Looks a stored value back up.
         * @param value a [storageValue], or null/unknown.
         * @return the matching unit, else the usual one for the region.
         */
        fun fromStorage(value: String?): TemperatureUnit = entries.firstOrNull { it.storageValue == value } ?: UnitPreferences.DEFAULT.temperature
    }
}

/**
 * Display unit for Barometric Pressure ("4101"); SenseCAP reports pascals, which isn't offered itself.
 * @property storageValue the stored string.
 * @property labelRes string resource of the picker label.
 * @property symbol the short suffix after a value.
 */
/** Display unit for Barometric Pressure ("4101"); SenseCAP reports pascals, which isn't offered itself. */
enum class PressureUnit(val storageValue: String, @StringRes val labelRes: Int, val symbol: String) {
    IN_HG("inHg", R.string.unit_inhg, "inHg"),
    MM_HG("mmHg", R.string.unit_mmhg, "mmHg"),
    HPA("hPa", R.string.unit_hpa, "hPa");

    /**
     * Converts SenseCAP's raw pascals to this unit.
     * @param pascals pressure in Pa.
     * @return the value in this unit.
     */
    fun convert(pascals: Double): Double = when (this) {
        IN_HG -> UnitConversion.pascalsToInHg(pascals)
        MM_HG -> UnitConversion.pascalsToMmHg(pascals)
        HPA -> UnitConversion.pascalsToHPa(pascals)
    }

    companion object {
        /**
         * Looks a stored value back up.
         * @param value a [storageValue], or null/unknown.
         * @return the matching unit, else the usual one for the region.
         */
        fun fromStorage(value: String?): PressureUnit = entries.firstOrNull { it.storageValue == value } ?: UnitPreferences.DEFAULT.pressure
    }
}

/**
 * Display unit for Wind Speed / Peak Wind Gust ("4105"/"4191"); SenseCAP reports m/s.
 * [SMOOTS_PER_FORTNIGHT] is the whimsical option the other platforms offer too.
 * @property storageValue the stored string.
 * @property labelRes string resource of the picker label.
 * @property symbol the short suffix after a value.
 */
enum class SpeedUnit(val storageValue: String, @StringRes val labelRes: Int, val symbol: String) {
    METERS_PER_SECOND("metersPerSecond", R.string.unit_mps, "m/s"),
    KNOTS("knots", R.string.unit_knots, "kn"),
    MPH("mph", R.string.unit_mph, "mph"),
    KPH("kph", R.string.unit_kph, "km/h"),
    SMOOTS_PER_FORTNIGHT("smootsPerFortnight", R.string.unit_smoots, "s/f");

    /**
     * Converts SenseCAP's raw m/s to this unit.
     * @param metersPerSecond speed in m/s.
     * @return the value in this unit.
     */
    fun convert(metersPerSecond: Double): Double = when (this) {
        METERS_PER_SECOND -> metersPerSecond
        KNOTS -> UnitConversion.mpsToKnots(metersPerSecond)
        MPH -> UnitConversion.mpsToMph(metersPerSecond)
        KPH -> UnitConversion.mpsToKph(metersPerSecond)
        SMOOTS_PER_FORTNIGHT -> UnitConversion.mpsToSmootsPerFortnight(metersPerSecond)
    }

    companion object {
        /**
         * Looks a stored value back up.
         * @param value a [storageValue], or null/unknown.
         * @return the matching unit, else the usual one for the region.
         */
        fun fromStorage(value: String?): SpeedUnit = entries.firstOrNull { it.storageValue == value } ?: UnitPreferences.DEFAULT.speed
    }
}

/**
 * Display unit for rain ("4113"/"4213"); SenseCAP reports millimeters.
 * @property storageValue the stored string, also the symbol shown after a value and in the picker.
 * @property millimetersPerUnit millimeters in one unit; a smoot is 1.7018 m.
 * @property decimals places shown, enough that one 0.254 mm bucket tip is visible.
 */
enum class RainUnit(val storageValue: String, private val millimetersPerUnit: Double, val decimals: Int) {
    MM("mm", 1.0, 1),
    INCHES("in", 25.4, 2),
    SMOOTS("smoots", 1701.8, 5);

    /** The suffix shown after a value. */
    /** The suffix shown after a value. */
    val symbol: String get() = storageValue

    /**
     * Converts SenseCAP's raw millimeters to this unit.
     * @param millimeters rain in mm (or mm per hour).
     * @return the unrounded value in this unit.
     */
    fun convert(millimeters: Double): Double = millimeters / millimetersPerUnit

    /**
     * Formats a value already in this unit, without the suffix.
     * @param value the converted value.
     * @param locale the number format's locale.
     * @return the value with [decimals] places.
     */
    fun number(value: Double, locale: Locale = Locale.ROOT): String = String.format(locale, "%.${decimals}f", value)

    companion object {
        /**
         * Looks a stored value back up.
         * @param value a [storageValue], or null/unknown.
         * @return the matching unit, else the usual one for the region.
         */
        fun fromStorage(value: String?): RainUnit = entries.firstOrNull { it.storageValue == value } ?: UnitPreferences.DEFAULT.rain
    }
}

/**
 * Sorts unit options alphabetically by their (localised) label, case-insensitively — what the
 * Units settings page lists, independent of declaration order.
 * @param units the options to sort.
 * @param label resolves an option to its label in the current language.
 * @return a new, sorted list.
 */
fun <T : Any> sortedByLabel(units: List<T>, label: (T) -> String): List<T> =
    units.sortedWith(compareBy(String.CASE_INSENSITIVE_ORDER) { label(it) })

/** The settings keys the unit choices are stored under — the same names as the iOS `@AppStorage` keys. */
object UnitPreferenceKeys {
    /** Key of the temperature unit (a [TemperatureUnit] storage value). */
    const val TEMPERATURE = "unitTemperature"

    /** Key of the pressure unit (a [PressureUnit] storage value). */
    const val PRESSURE = "unitPressure"

    /** Key of the wind-speed unit (a [SpeedUnit] storage value). */
    const val SPEED = "unitSpeed"

    /** Key of the rain unit (a [RainUnit] storage value). */
    const val RAIN = "unitRain"
}

/**
 * The unit choices bundled together.
 * @property temperature the temperature unit.
 * @property pressure the pressure unit.
 * @property speed the wind-speed unit.
 * @property rain the rain unit.
 */
/** The unit choices bundled together. */
data class UnitPreferences(
    val temperature: TemperatureUnit,
    val pressure: PressureUnit,
    val speed: SpeedUnit,
    val rain: RainUnit = RainUnit.MM,
) {
    companion object {
        /** Units for a locale that names no country, as on the web page and the displays. */
        val FALLBACK = UnitPreferences(TemperatureUnit.CELSIUS, PressureUnit.MM_HG, SpeedUnit.KNOTS, RainUnit.MM)

        /** Countries that give temperatures in °F. These sets are from Unicode CLDR's unit preferences for weather. */
        private val FAHRENHEIT_REGIONS = setOf("BS", "BZ", "KY", "PR", "PW", "US")

        /** Countries that give wind speeds in mph. */
        private val MPH_REGIONS = setOf("GB", "US")

        /** Countries that give wind speeds in m/s. All others use km/h. */
        private val METERS_PER_SECOND_REGIONS = setOf("CN", "DK", "FI", "JP", "KR", "NO", "PL", "RU", "SE", "UA")

        /** Countries that give air pressure in mmHg. The US uses inHg and all others hPa. */
        private val MM_HG_REGIONS = setOf("MX", "RU")

        /** The units used until the user chooses: the usual ones for this device's locale. */
        val DEFAULT = usual(Locale.getDefault())

        /**
         * The units usual for weather in a locale's country. Android can't be asked for all of these before version 13.
         * @param locale any locale. Its "mu" extension, set by Android's regional preferences, overrides the temperature unit.
         * @return its units, or [FALLBACK] when it names no country.
         */
        fun usual(locale: Locale): UnitPreferences {
            val region = locale.country.uppercase(Locale.ROOT)
            if (region.length != 2) return FALLBACK
            val fahrenheit = when (locale.getUnicodeLocaleType("mu")) {
                "fahrenhe" -> true
                "celsius" -> false
                else -> region in FAHRENHEIT_REGIONS
            }
            return UnitPreferences(
                if (fahrenheit) TemperatureUnit.FAHRENHEIT else TemperatureUnit.CELSIUS,
                when (region) {
                    "US" -> PressureUnit.IN_HG
                    in MM_HG_REGIONS -> PressureUnit.MM_HG
                    else -> PressureUnit.HPA
                },
                when (region) {
                    in MPH_REGIONS -> SpeedUnit.MPH
                    in METERS_PER_SECOND_REGIONS -> SpeedUnit.METERS_PER_SECOND
                    else -> SpeedUnit.KPH
                },
                if (region == "US") RainUnit.INCHES else RainUnit.MM,
            )
        }
    }
}
