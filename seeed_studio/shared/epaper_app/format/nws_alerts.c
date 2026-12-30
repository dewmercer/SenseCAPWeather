// seeed_studio/shared/epaper_app/format/nws_alerts.c
// Purpose:
//   Implementation of format/nws_alerts.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "format/nws_alerts.h"

#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "format/iso_time.h"

// Most alerts considered from one response. Far more than one place ever has.
#define CANDIDATES_MAX 32

// An alert being sorted. Its text points into the parsed JSON.
typedef struct {
    const char *event;    // never empty
    const char *headline; // may be ""
    int severity;         // a nws_severity_t
    int64_t starts;       // Unix seconds, or INT64_MAX if not given (sorts last)
    int64_t ends;         // Unix seconds, or 0 if not given
    int order;            // place in the response, to keep the sort stable
} candidate_t;

// Reads a text field, skipping leading white space.
// props: the alert's properties. name: field name.
// Returns: the text, or "" if it's missing or not a string.
static const char *text_of(const cJSON *props, const char *name)
{
    const char *s = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(props, name));
    if (s == NULL) return "";
    while (isspace((unsigned char)*s)) s++;
    return s;
}

// Reads the first of two time fields that parses.
// props: as above. a, b: field names. fallback: result if neither parses.
// Returns: Unix seconds, or fallback.
static int64_t time_of(const cJSON *props, const char *a, const char *b, int64_t fallback)
{
    time_t t;
    if (iso_time_parse(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(props, a)), &t, NULL)) return t;
    if (iso_time_parse(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(props, b)), &t, NULL)) return t;
    return fallback;
}

// Maps NWS's severity word. text: any string. Returns: the severity.
static int severity_of(const char *text)
{
    static const char *const NAMES[] = {"Extreme", "Severe", "Moderate", "Minor"};
    for (int i = 0; i < 4; i++) {
        if (strcmp(text, NAMES[i]) == 0) return i;
    }
    return NWS_SEVERITY_UNKNOWN;
}

// qsort() comparator: severity, then start, then response order.
// a, b: candidate_t pointers. Returns: <0, 0 or >0.
static int compare(const void *a, const void *b)
{
    const candidate_t *x = a, *y = b;
    if (x->severity != y->severity) return x->severity - y->severity;
    if (x->starts != y->starts) return x->starts < y->starts ? -1 : 1;
    return x->order - y->order;
}

// See nws_alerts.h.
bool nws_alerts_parse(const char *json, time_t now, nws_alerts_t *out)
{
    cJSON *root = cJSON_Parse(json);
    const cJSON *features = cJSON_GetObjectItemCaseSensitive(root, "features");
    if (!cJSON_IsArray(features)) {
        cJSON_Delete(root);
        return false;
    }
    memset(out, 0, sizeof(*out));
    candidate_t found[CANDIDATES_MAX];
    int count = 0;
    const cJSON *feature;
    cJSON_ArrayForEach(feature, features) {
        const cJSON *props = cJSON_GetObjectItemCaseSensitive(feature, "properties");
        if (count == CANDIDATES_MAX) break;
        if (!cJSON_IsObject(props) || strcmp(text_of(props, "messageType"), "Cancel") == 0) continue;
        candidate_t c = {
            .event = text_of(props, "event"),
            .headline = text_of(props, "headline"),
            .severity = severity_of(text_of(props, "severity")),
            .starts = time_of(props, "onset", "effective", INT64_MAX),
            .ends = time_of(props, "ends", "expires", 0),
            .order = count,
        };
        if (c.event[0] == '\0' || (c.ends != 0 && c.ends <= (int64_t)now)) continue;
        bool repeat = false;
        for (int i = 0; i < count && !repeat; i++) {
            repeat = strcmp(found[i].event, c.event) == 0 && strcmp(found[i].headline, c.headline) == 0;
        }
        if (!repeat) found[count++] = c;
    }
    qsort(found, (size_t)count, sizeof(found[0]), compare);
    out->total = (uint8_t)count;
    for (int i = 0; i < count && i < NWS_ALERTS_MAX; i++) {
        nws_alert_t *alert = &out->items[out->shown++];
        snprintf(alert->event, sizeof(alert->event), "%s", found[i].event);
        alert->severity = (uint8_t)found[i].severity;
        alert->ends = found[i].ends;
    }
    cJSON_Delete(root);
    return true;
}

// See nws_alerts.h.
bool nws_alerts_has_new(const nws_alerts_t *before, const nws_alerts_t *after)
{
    if (after->total > before->total) return true;
    for (uint8_t i = 0; i < after->shown; i++) {
        bool known = false;
        for (uint8_t j = 0; j < before->shown && !known; j++) {
            known = strcmp(after->items[i].event, before->items[j].event) == 0;
        }
        if (!known) return true;
    }
    return false;
}
