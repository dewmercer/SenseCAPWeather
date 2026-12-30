// seeed_studio/shared/epaper_app/format/nws_alerts.h
// Purpose:
//   National Weather Service alert model and parsing of its /alerts/active response.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

// The same filtering and ordering rules as every other platform; a C port of
// ios/SenseCAP_Weather/Models/NWSAlert.swift. Pure; no networking.

// Alerts kept for display; any beyond these are only counted.
#define NWS_ALERTS_MAX 3
// Longest event name kept, in bytes including the NUL.
#define NWS_ALERT_EVENT_MAX 48

// Severity, most severe first, so a lower value sorts earlier.
typedef enum {
    NWS_SEVERITY_EXTREME = 0,
    NWS_SEVERITY_SEVERE,
    NWS_SEVERITY_MODERATE,
    NWS_SEVERITY_MINOR,
    NWS_SEVERITY_UNKNOWN,
} nws_severity_t;

// One alert in force.
typedef struct {
    char event[NWS_ALERT_EVENT_MAX]; // e.g. "Wind Advisory", in English as NWS sends it
    uint8_t severity;                // a nws_severity_t
    int64_t ends;                    // Unix seconds, or 0 if not given
} nws_alert_t;

// The alerts in force.
typedef struct {
    uint8_t shown;  // valid entries in items, 0..NWS_ALERTS_MAX
    uint8_t total;  // alerts in force, at most 255
    nws_alert_t items[NWS_ALERTS_MAX];
} nws_alerts_t;

// Parses a response: drops cancellations, unnamed and ended alerts, and
// repeats of an event and headline; sorts by severity, then start time.
// json: response text. now: Unix seconds.
// out: replaced only on success; must not be NULL.
// Returns: true, or false if json isn't a list of alerts, which says nothing
// about whether any are in force.
bool nws_alerts_parse(const char *json, time_t now, nws_alerts_t *out);

// Whether an alert has been issued since an earlier list. A changed end time,
// or an alert ending, doesn't count.
// before: the earlier list. after: the current one.
// Returns: true if after lists an event that before doesn't, or counts more alerts.
bool nws_alerts_has_new(const nws_alerts_t *before, const nws_alerts_t *after);
