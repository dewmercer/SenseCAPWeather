// android/app/src/test/java/org/davemercer/sensecapweather/models/ForecastModelTest.kt
//
// Purpose:
//   Tests for ForecastModel: storage round trips, the fall-back-to-Automatic rule for unknown values,
//   and the Open-Meteo ids pinned by the spec.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.models

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Test

/** Tests for the persisted forecast-source setting. */
class ForecastModelTest {
    /** A missing, empty or removed-model stored value must read as Automatic. */
    @Test fun unknownStoredValueIsAutomatic() {
        assertEquals(ForecastModel.AUTOMATIC, ForecastModel.fromStorage(null))
        assertEquals(ForecastModel.AUTOMATIC, ForecastModel.fromStorage(""))
        assertEquals(ForecastModel.AUTOMATIC, ForecastModel.fromStorage("not_a_model"))
    }

    /** Every case must survive being written to and read back from storage. */
    @Test fun roundTripEveryCase() {
        ForecastModel.entries.forEach { assertEquals(it, ForecastModel.fromStorage(it.storageValue)) }
    }

    /** Automatic has no Open-Meteo id; every other case has one. */
    @Test fun automaticHasNoOpenMeteoId() {
        assertNull(ForecastModel.AUTOMATIC.openMeteoId)
        ForecastModel.entries.filter { it != ForecastModel.AUTOMATIC }.forEach { assertNotNull(it.openMeteoId) }
    }

    /** The cross-platform key and ids are fixed by the spec. */
    @Test fun specPinnedValues() {
        assertEquals("forecastModel", ForecastModel.STORAGE_KEY)
        assertEquals("ecmwf_ifs025", ForecastModel.ECMWF.openMeteoId)
        assertEquals("automatic", ForecastModel.AUTOMATIC.storageValue)
    }
}
