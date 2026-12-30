// seeed_studio/shared/weather_core/format/measurement.h
// Purpose:
//   Label, unit and tile order metadata for SenseCAP measurement_ids.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

// Label/unit metadata for SenseCAP measurement_ids — mirrors
// ios/SenseCAP_Weather/Models/Measurement.swift's MeasurementInfo /
// apache/cgi-bin/_measurements.py. Icons depend on the screen's fonts, so
// they aren't here: see seeed_studio/indicator/main/ui/measurement_icon.h.

typedef struct {
    // SenseCAP's numeric measurement_id, as a decimal string (e.g.
    // "4097"). Never NULL for a valid measurement_info_t.
    const char *measurement_id;
    // Human-readable tile title (e.g. "Temperature"). Never NULL;
    // may be a generated string ("Measurement <id>") for unrecognized ids
    // — see measurement_info_for()'s fallback case.
    const char *label;
    // SenseCAP's own unit string for this measurement (e.g. "\xC2\xB0""C").
    // Only used as-is for measurement_ids ReadingFormatter-equivalent code
    // doesn't override with a user-selected unit (see unit_conversion.h).
    // Never NULL; may be the empty string "" for a unitless measurement
    // (e.g. UV Index) or an unrecognized id.
    const char *unit;
} measurement_info_t;

// Looks up display metadata for a measurement_id. Never returns NULL: an
// unrecognized id gets a generic fallback (label = "Measurement <id>",
// unit = ""), same as MeasurementInfo.info(for:)'s default case.
//
// measurement_id: a NUL-terminated SenseCAP measurement_id string (e.g.
// "4097"). Any string is accepted — one not in the known table simply
// produces the fallback described above rather than an error. Must not
// be NULL.
//
// Returns: a non-NULL pointer to a measurement_info_t. For a known id
// this points into this file's static kKnownMeasurements table and
// remains valid for the life of the program. For an unrecognized id it
// points into a `_Thread_local` scratch buffer that this same function
// overwrites on its next call from the same task — callers must copy out
// anything they need to keep before calling this again from that task.
const measurement_info_t *measurement_info_for(const char *measurement_id);

// Tile display order — mirrors MeasurementInfo.priority/sortKey. Lower
// return value sorts earlier.
//
// measurement_id: a NUL-terminated SenseCAP measurement_id string. Any
// string is accepted. Must not be NULL.
//
// Returns: an int in [0, PRIORITY_COUNT) (this file's kPriorityOrder
// index) for a known id, the index being its rank (0 = highest
// priority/first tile). Returns INT_MAX for any id not in the known
// priority list — such ids sort after every known id; the caller is
// responsible for breaking further ties (e.g. by measurement_id string
// order), which plain comparison already does well enough that this
// function doesn't need to.
int measurement_priority_rank(const char *measurement_id);
