// android/app/src/test/java/org/davemercer/sensecapweather/formatting/UnitConversionTest.kt
//
// Purpose:
//   Tests for the unit conversions, the unit preference enums and ReadingFormatter.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.formatting

import org.junit.Assert.assertEquals
import org.junit.Test

/** Port of ios/SenseCAP_WeatherTests/Formatting/UnitConversionTests.swift (UnitConversionTests). */
class UnitConversionTest {
    /** 0 and 100 °C convert to 32 and 212 °F. */
    @Test fun celsiusToFahrenheit() {
        assertEquals(32.0, UnitConversion.celsiusToFahrenheit(0.0), 0.0)
        assertEquals(212.0, UnitConversion.celsiusToFahrenheit(100.0), 0.0)
    }

    /** Standard pressure is 29.92 inHg. */
    @Test fun pascalsToInHg() = assertEquals(29.92, UnitConversion.pascalsToInHg(101325.0), 0.01)
    /** Standard pressure is 760 mmHg. */
    @Test fun pascalsToMmHg() = assertEquals(760.0, UnitConversion.pascalsToMmHg(101325.0), 0.1)
    /** Standard pressure is 1013.3 hPa. */
    @Test fun pascalsToHPa() = assertEquals(1013.3, UnitConversion.pascalsToHPa(101325.0), 0.1)
    /** 1 m/s converts to knots, to 0.1. */
    @Test fun mpsToKnots() = assertEquals(1.9, UnitConversion.mpsToKnots(1.0), 0.0)
    /** 1 m/s converts to mph, to 0.1. */
    @Test fun mpsToMph() = assertEquals(2.2, UnitConversion.mpsToMph(1.0), 0.0)
    /** 1 m/s converts to km/h. */
    @Test fun mpsToKph() = assertEquals(3.6, UnitConversion.mpsToKph(1.0), 0.0)
    /** 1 m/s converts to whole smoots per fortnight. */
    @Test fun mpsToSmootsPerFortnight() = assertEquals(710777.0, UnitConversion.mpsToSmootsPerFortnight(1.0), 0.0)
    /** Results are rounded to 0.1. */
    @Test fun roundsToOneDecimalPlace() = assertEquals(32.0, UnitConversion.celsiusToFahrenheit(0.001), 0.0)

    /** Swift's `.rounded()` rounds half away from zero; Kotlin's `round` is half-even. */
    @Test fun roundsHalfAwayFromZeroLikeSwift() {
        assertEquals(-3.0, roundHalfAwayFromZero(-2.5), 0.0)
        assertEquals(3.0, roundHalfAwayFromZero(2.5), 0.0)
        assertEquals(1.0, roundHalfAwayFromZero(0.5), 0.0)
        assertEquals(-2.0, roundHalfAwayFromZero(-2.4), 0.0)
    }
}

/** Port of UnitPreferenceTests. */
class UnitPreferenceTest {
    /** Celsius leaves the value and shows °C. */
    @Test fun temperatureCelsiusIsPassthrough() {
        assertEquals(21.0, TemperatureUnit.CELSIUS.convert(21.0), 0.0)
        assertEquals("°C", TemperatureUnit.CELSIUS.symbol)
    }

    /** Fahrenheit converts and shows °F. */
    @Test fun temperatureFahrenheitConverts() {
        assertEquals(32.0, TemperatureUnit.FAHRENHEIT.convert(0.0), 0.0)
        assertEquals("°F", TemperatureUnit.FAHRENHEIT.symbol)
    }

    /** Each pressure unit converts and has its symbol. */
    @Test fun pressureUnitsConvert() {
        assertEquals(29.92, PressureUnit.IN_HG.convert(101325.0), 0.01)
        assertEquals(760.0, PressureUnit.MM_HG.convert(101325.0), 0.1)
        assertEquals(1013.3, PressureUnit.HPA.convert(101325.0), 0.1)
        assertEquals("inHg", PressureUnit.IN_HG.symbol)
        assertEquals("mmHg", PressureUnit.MM_HG.symbol)
        assertEquals("hPa", PressureUnit.HPA.symbol)
    }

    /** Each speed unit converts. */
    @Test fun speedUnitsConvert() {
        assertEquals(1.0, SpeedUnit.METERS_PER_SECOND.convert(1.0), 0.0)
        assertEquals(1.9, SpeedUnit.KNOTS.convert(1.0), 0.0)
        assertEquals(2.2, SpeedUnit.MPH.convert(1.0), 0.0)
        assertEquals(3.6, SpeedUnit.KPH.convert(1.0), 0.0)
        assertEquals(710777.0, SpeedUnit.SMOOTS_PER_FORTNIGHT.convert(1.0), 0.0)
        assertEquals("s/f", SpeedUnit.SMOOTS_PER_FORTNIGHT.symbol)
    }

    /** Stored strings match iOS, and an unknown one gives the default. */
    @Test fun storageValuesMatchIOSRawValues() {
        assertEquals(listOf("celsius", "fahrenheit"), TemperatureUnit.entries.map { it.storageValue })
        assertEquals(listOf("inHg", "mmHg", "hPa"), PressureUnit.entries.map { it.storageValue })
        assertEquals(listOf("metersPerSecond", "knots", "mph", "kph", "smootsPerFortnight"), SpeedUnit.entries.map { it.storageValue })
        assertEquals(UnitPreferences.DEFAULT.speed, SpeedUnit.fromStorage("bogus"))
    }

    /** Units sort alphabetically by label. */
    @Test fun sortedByLabel() {
        val english = mapOf(
            TemperatureUnit.CELSIUS to "Celsius (°C)", TemperatureUnit.FAHRENHEIT to "Fahrenheit (°F)",
            PressureUnit.IN_HG to "Inches of Mercury (inHg)", PressureUnit.MM_HG to "Millimeters of Mercury (mmHg)",
            PressureUnit.HPA to "Hectopascals (hPa)",
            SpeedUnit.METERS_PER_SECOND to "Meters/Second (m/s)", SpeedUnit.KNOTS to "Knots (kn)",
            SpeedUnit.MPH to "Miles/Hour (mph)", SpeedUnit.KPH to "Kilometers/Hour (km/h)",
            SpeedUnit.SMOOTS_PER_FORTNIGHT to "Smoots/Fortnight (s/f)",
        )
        /**
         * Looks up a unit's English label.
         * @param it a unit enum value.
         * @return its label.
         */
        val label: (Any) -> String = { english.getValue(it as Enum<*>) }
        assertEquals(listOf(TemperatureUnit.CELSIUS, TemperatureUnit.FAHRENHEIT), sortedByLabel(TemperatureUnit.entries, label))
        assertEquals(listOf(PressureUnit.HPA, PressureUnit.IN_HG, PressureUnit.MM_HG), sortedByLabel(PressureUnit.entries, label))
        assertEquals(
            listOf(SpeedUnit.KPH, SpeedUnit.KNOTS, SpeedUnit.METERS_PER_SECOND, SpeedUnit.MPH, SpeedUnit.SMOOTS_PER_FORTNIGHT),
            sortedByLabel(SpeedUnit.entries, label),
        )
    }
}

/** Port of ReadingFormatterTests. */
class ReadingFormatterTest {
    /** The default units used by the tests. */
    private val default = UnitPreferences.FALLBACK

    /** Temperature shows in the chosen unit. */
    @Test fun temperatureRendersSelectedUnit() {
        assertEquals("0 °C", ReadingFormatter.displayString("4097", 0.0, "°C", default))
        assertEquals("32 °F", ReadingFormatter.displayString("4097", 0.0, "°C", UnitPreferences(TemperatureUnit.FAHRENHEIT, PressureUnit.IN_HG, SpeedUnit.KNOTS)))
    }

    /** Pressure shows in the chosen unit. */
    @Test fun pressureRendersSelectedUnit() {
        assertEquals("760 mmHg", ReadingFormatter.displayString("4101", 101325.0, "Pa", default))
        assertEquals("29.92 inHg", ReadingFormatter.displayString("4101", 101325.0, "Pa", UnitPreferences(TemperatureUnit.FAHRENHEIT, PressureUnit.IN_HG, SpeedUnit.KNOTS)))
        assertEquals("1013.3 hPa", ReadingFormatter.displayString("4101", 101325.0, "Pa", UnitPreferences(TemperatureUnit.FAHRENHEIT, PressureUnit.HPA, SpeedUnit.KNOTS)))
    }

    /** Rain in mm shows one decimal place. */
    @Test fun rainRendersOneDecimalPlace() {
        assertEquals("3.0 mm", ReadingFormatter.displayString("4213", 3.048, "mm", default))
        assertEquals("0.8 mm/hour", ReadingFormatter.displayString("4113", 0.762, "mm/hour", default))
    }

    /** Whole rain amounts keep their decimal place. */
    @Test fun wholeNumberRainKeepsItsDecimalPlace() {
        assertEquals("0.0 mm", ReadingFormatter.displayString("4213", 0.0, "mm", default))
        assertEquals("12.0 mm", ReadingFormatter.displayString("4213", 12.0, "mm", default))
    }

    /** Wind speed shows in the chosen unit. */
    @Test fun windSpeedRendersSelectedUnit() {
        assertEquals("1.9 kn", ReadingFormatter.displayString("4105", 1.0, "m/s", default))
        assertEquals("3.6 km/h", ReadingFormatter.displayString("4105", 1.0, "m/s", UnitPreferences(TemperatureUnit.FAHRENHEIT, PressureUnit.IN_HG, SpeedUnit.KPH)))
    }

    /** Peak gust is formatted like wind speed. */
    @Test fun peakWindGustRendersSelectedUnit() = assertEquals("1.9 kn", ReadingFormatter.displayString("4191", 1.0, "m/s", default))
    /** An unconverted measurement keeps its value and unit. */
    @Test fun genericMeasurementUsesRawValueAndUnit() = assertEquals("55 %", ReadingFormatter.displayString("4098", 55.0, "%", default))
    /** No unit means no trailing space. */
    @Test fun emptyUnitOmitsTrailingSpace() = assertEquals("3", ReadingFormatter.displayString("4190", 3.0, "", default))

    /** The chart value of a temperature is converted. */
    @Test fun chartValueForTemperature() {
        val (value, unit) = ReadingFormatter.chartValue("4097", 0.0, "°C", default.copy(temperature = TemperatureUnit.FAHRENHEIT))
        assertEquals(32.0, value, 0.0)
        assertEquals("°F", unit)
    }

    /** An unconverted measurement passes through to the chart. */
    @Test fun chartValueForUnknownMeasurementPassesThrough() {
        val (value, unit) = ReadingFormatter.chartValue("4098", 55.0, "%", default)
        assertEquals(55.0, value, 0.0)
        assertEquals("%", unit)
    }

    /** Trailing zeros are removed. */
    @Test fun formatValueDropsTrailingZeros() {
        assertEquals("1.5", ReadingFormatter.formatValue(1.50))
        assertEquals("1", ReadingFormatter.formatValue(1.0))
    }

    /** Significant decimals are kept. */
    @Test fun formatValueKeepsSignificantDecimals() = assertEquals("1.23", ReadingFormatter.formatValue(1.23))
    /** Negative numbers format. */
    @Test fun formatValueHandlesNegativeNumbers() = assertEquals("-5", ReadingFormatter.formatValue(-5.0))

    /** Output matches Python's general format. */
    @Test fun formatValueMatchesPythonGeneralFormat() {
        assertEquals("0.254", ReadingFormatter.formatValue(0.254))
        assertEquals("12345.7", ReadingFormatter.formatValue(12345.678))
        assertEquals("0.123457", ReadingFormatter.formatValue(0.123456789))
        assertEquals("1013.25", ReadingFormatter.formatValue(1013.25))
        assertEquals("120000", ReadingFormatter.formatValue(120000.0))
        assertEquals("0", ReadingFormatter.formatValue(0.0))
    }

    /** Exponential notation starts at the same thresholds as Python's. */
    @Test fun formatValueUsesExponentialNotationAtTheSameThresholdsAsPython() {
        assertEquals("1e+06", ReadingFormatter.formatValue(1_000_000.0))
        assertEquals("1.23457e+06", ReadingFormatter.formatValue(1_234_567.0))
        assertEquals("999999", ReadingFormatter.formatValue(999_999.4))
        assertEquals("1e+06", ReadingFormatter.formatValue(999_999.6))
        assertEquals("0.0001", ReadingFormatter.formatValue(0.0001))
        assertEquals("1e-05", ReadingFormatter.formatValue(0.00001))
    }

    /** Rain shows in inches and smoots with their decimals. */
    @Test fun rainRendersSelectedUnit() {
        val inches = UnitPreferences.FALLBACK.copy(rain = RainUnit.INCHES)
        assertEquals("1.00 in", ReadingFormatter.displayString("4213", 25.4, "mm", inches))
        assertEquals("1.00 in/hour", ReadingFormatter.displayString("4113", 25.4, "mm/hour", inches))
        val smoots = UnitPreferences.FALLBACK.copy(rain = RainUnit.SMOOTS)
        assertEquals("0.00015 smoots", ReadingFormatter.displayString("4213", 0.254, "mm", smoots))
    }
}

/** The units used until the user chooses, which depend on the region. */
class RegionalUnitsTest {
    /** Each country gets its own usual units, and a locale without one gets the fallback. */
    @Test fun usualUnitsFollowTheCountry() {
        val expected = mapOf(
            "en-US" to UnitPreferences(TemperatureUnit.FAHRENHEIT, PressureUnit.IN_HG, SpeedUnit.MPH, RainUnit.INCHES),
            "en-GB" to UnitPreferences(TemperatureUnit.CELSIUS, PressureUnit.HPA, SpeedUnit.MPH, RainUnit.MM),
            "fr-FR" to UnitPreferences(TemperatureUnit.CELSIUS, PressureUnit.HPA, SpeedUnit.KPH, RainUnit.MM),
            "sv-SE" to UnitPreferences(TemperatureUnit.CELSIUS, PressureUnit.HPA, SpeedUnit.METERS_PER_SECOND, RainUnit.MM),
            "es-MX" to UnitPreferences(TemperatureUnit.CELSIUS, PressureUnit.MM_HG, SpeedUnit.KPH, RainUnit.MM),
            "en" to UnitPreferences.FALLBACK,
            "en-001" to UnitPreferences.FALLBACK,
        )
        for ((tag, units) in expected) assertEquals(tag, units, UnitPreferences.usual(java.util.Locale.forLanguageTag(tag)))
    }

    /** The temperature unit in Android's regional preferences wins over the country's usual one. */
    @Test fun temperaturePreferenceWins() {
        assertEquals(TemperatureUnit.CELSIUS, UnitPreferences.usual(java.util.Locale.forLanguageTag("en-US-u-mu-celsius")).temperature)
        assertEquals(TemperatureUnit.FAHRENHEIT, UnitPreferences.usual(java.util.Locale.forLanguageTag("fr-FR-u-mu-fahrenhe")).temperature)
    }
}
