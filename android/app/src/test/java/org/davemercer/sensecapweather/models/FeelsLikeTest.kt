// android/app/src/test/java/org/davemercer/sensecapweather/models/FeelsLikeTest.kt
//
// Purpose:
//   Tests for the feels-like temperature.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.models

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

/** Port of ios/SenseCAP_WeatherTests/Models/FeelsLikeTests.swift. */
class FeelsLikeTest {
    /** Cold and windy gives the wind chill. */
    @Test fun windChill() = assertEquals(-20.3, FeelsLike.temperatureC(-10.0, 80.0, 10.0)!!, 0.0)

    /** Hot and humid or dry gives the heat index. */
    @Test fun heatIndex() {
        assertEquals(40.7, FeelsLike.temperatureC(35.0, 50.0, 1.0)!!, 0.0)
        assertEquals(40.8, FeelsLike.temperatureC(30.0, 90.0, 2.0)!!, 0.0)
        assertEquals(36.7, FeelsLike.temperatureC(40.0, 10.0, 1.0)!!, 0.0)
    }

    /** Null when neither formula applies or an input is missing. */
    @Test fun notApplicable() {
        assertNull(FeelsLike.temperatureC(20.0, 50.0, 5.0))
        assertNull(FeelsLike.temperatureC(5.0, 90.0, 0.5))
        assertNull(FeelsLike.temperatureC(35.0, null, 1.0))
        assertNull(FeelsLike.temperatureC(-10.0, 80.0, null))
    }
}
