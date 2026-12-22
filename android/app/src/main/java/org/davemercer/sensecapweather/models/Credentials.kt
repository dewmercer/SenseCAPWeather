// android/app/src/main/java/org/davemercer/sensecapweather/models/Credentials.kt
//
// Purpose:
//   The data class holding the station's Device EUI and SenseCAP API credentials.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.models

/**
 * The station's SenseCAP credentials — a port of the Swift `Credentials`.
 * @property deviceEUI the station's Device EUI (not secret; 16 hex digits).
 * @property apiID the SenseCAP API ID (secret, stored encrypted).
 * @property apiKey the SenseCAP API key (secret, stored encrypted).
 */
data class Credentials(val deviceEUI: String, val apiID: String, val apiKey: String)
