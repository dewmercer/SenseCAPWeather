// android/build.gradle.kts
//
// Purpose:
//   Top-level build file: declares the plugins the `:app` module applies, without applying them here.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

plugins {
    alias(libs.plugins.android.application) apply false
    alias(libs.plugins.kotlin.compose) apply false
    alias(libs.plugins.kotlin.serialization) apply false
}
