// android/app/src/main/java/org/davemercer/sensecapweather/models/Severity.kt
//
// Purpose:
//   The severity scale that colours the UV Index and Air Quality badges.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.models

/**
 * The four-level scale that colours the UV Index and Air Quality badges — a port of
 * ios/SenseCAP_Weather/Models/Severity.swift. GOOD is green, WARNING yellow, SERIOUS orange,
 * CRITICAL red (see ui/Theme.kt).
 */
enum class Severity { GOOD, WARNING, SERIOUS, CRITICAL }
