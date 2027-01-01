// seeed_studio/shared/epaper_app/ui/banners.c
// Purpose:
//   Implementation of ui/banners.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "ui/banners.h"

#include <stdio.h>
#include <string.h>

#include "format/i18n.h"
#include "format/station_health.h"
#include "model/schedule.h"
#include "ui/text_format.h"

// See banners.h.
int banners_choose(const snapshot_t *s, const page_context_t *c, int max, banner_t *out)
{
    int used = 0;
    char when[40];
    if (s->failures >= SCHEDULE_FAILURES_BEFORE_NOTICE) {
        text_when(s->updated, c->now, s->utc_offset_s, when, sizeof(when));
        snprintf(out[used].text, sizeof(out[used].text), tr("No connection since %s"), when);
        out[used++].fill = INK_BLACK;
    }
    char health[192];
    size_t warnings = station_health_format(health, sizeof(health), (time_t)s->reading_time, s->has_status ? &s->status : NULL,
                                            c->now, s->utc_offset_s, NULL);
    // Without a connection the readings are bound to be old; don't say it twice.
    if (used > 0) warnings = 0;
    // Leave the station at least one line when there are several alerts, unless there's only one line.
    int room = max - used - (warnings > 0 && max > 1 ? 1 : 0);
    int shown = s->alerts.shown < room ? s->alerts.shown : room;
    for (int i = 0; i < shown; i++) {
        const nws_alert_t *alert = &s->alerts.items[i];
        char *text = out[used].text;
        const size_t size = sizeof(out[used].text);
        int n = snprintf(text, size, "%s", alert->event);
        if (alert->ends > 0) {
            char until[64];
            text_when(alert->ends, c->now, s->utc_offset_s, when, sizeof(when));
            snprintf(until, sizeof(until), tr("Until %s"), when);
            n += snprintf(text + n, size - (size_t)n, " \xC2\xB7 %s", until);
        }
        if (i == shown - 1 && s->alerts.total > shown) {
            snprintf(text + n, size - (size_t)n, "  (+%d)", s->alerts.total - shown);
        }
        out[used++].fill = alert->severity <= NWS_SEVERITY_SEVERE ? INK_RED : INK_YELLOW;
    }
    char *line = health;
    for (size_t i = 0; i < warnings && used < max; i++) {
        char *end = strchr(line, '\n');
        if (end != NULL) *end = '\0';
        snprintf(out[used].text, sizeof(out[used].text), "%s", line);
        out[used++].fill = INK_BLACK;
        if (end == NULL) break;
        line = end + 1;
    }
    return used;
}
