// seeed_studio/shared/epaper_app/ui/page_forecast.c
// Purpose:
//   The Forecast page: the next 24 hours and 7 days.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include <stdio.h>
#include <string.h>

#include "format/i18n.h"
#include "format/day_records.h"
#include "format/unit_preferences.h"
#include "ui/gfx.h"
#include "ui/pages.h"
#include "ui/text_format.h"
#include "ui/weather_icon.h"

// Miles per hour in a metre per second.
#define MPH_PER_MPS 2.2369362920544

// Open-Meteo model ids and the names shown for them.
static const char *const MODEL_NAMES[][2] = {
    {"best_match", "Best Match"},        {"ecmwf_ifs025", "ECMWF"},
    {"gfs_seamless", "GFS"},             {"icon_seamless", "DWD ICON"},
    {"gem_seamless", "GEM"},             {"meteofrance_seamless", "M\xC3\xA9t\xC3\xA9o-France"},
    {"ukmo_seamless", "UK Met Office"},  {"jma_seamless", "JMA"},
};

// Wind as "SW 12 kn", or "" if not known. mph: speed or FORECAST_NONE.
// with_unit: false leaves the unit out, for the narrow hourly columns.
// dir: English compass point or "". out/size: destination. Returns: nothing (void).
static void wind_text(int16_t mph, const char *dir, bool with_unit, char *out, size_t size)
{
    out[0] = '\0';
    if (mph == FORECAST_NONE) return;
    double value;
    const char *unit;
    unit_preferences_apply("4105", mph / MPH_PER_MPS, "m/s", &value, &unit);
    snprintf(out, size, "%s%s%.0f%s%s", dir[0] ? tr(dir) : "", dir[0] ? " " : "", value, with_unit ? " " : "",
             with_unit ? unit : "");
}

// See pages.h.
void page_forecast_draw(int top, const snapshot_t *s, const page_context_t *c)
{
    const forecast_t *f = &s->forecast;
    if (f->source == FORECAST_SOURCE_NONE || (f->hour_count == 0 && f->day_count == 0)) {
        gfx_text_wrap(GFX_WIDTH / 2, 240, 640, 2, &FONT_24, INK_BLACK, ALIGN_CENTER, tr("No Forecast Available"));
        return;
    }
    char text[96];
    gfx_text(12, top + 23, &FONT_18, INK_BLACK, ALIGN_LEFT, tr("24 Hours"));
    double unused;
    const char *unit;
    unit_preferences_apply("4105", 0, "m/s", &unused, &unit);
    snprintf(text, sizeof(text), "%s: %s", tr("Wind Speed"), unit);
    gfx_text(GFX_WIDTH - 12, top + 23, &FONT_15, INK_BLACK, ALIGN_RIGHT, text);
    for (int i = 0; i < f->hour_count; i++) {
        const forecast_hour_t *h = &f->hours[i];
        const int x = i * GFX_WIDTH / FORECAST_HOURS + GFX_WIDTH / FORECAST_HOURS / 2;
        text_time(h->time, s->utc_offset_s, text, sizeof(text));
        gfx_text(x, top + 48, &FONT_18, INK_BLACK, ALIGN_CENTER, text);
        weather_icon_draw(x, top + 82, (forecast_icon_t)h->icon);
        text_forecast_temp(h->temp_f, text, sizeof(text));
        gfx_text(x, top + 134, &FONT_24, INK_BLACK, ALIGN_CENTER, text);
        if (h->pop != FORECAST_NONE && h->pop > 0) {
            snprintf(text, sizeof(text), "%d%%", h->pop);
            gfx_text(x, top + 156, &FONT_18, INK_BLUE, ALIGN_CENTER, text);
        }
        wind_text(h->wind_mph, h->wind_dir, false, text, sizeof(text));
        gfx_text_fit(x, top + 176, GFX_WIDTH / FORECAST_HOURS - 4, &FONT_15, INK_BLACK, ALIGN_CENTER, text);
    }

    top += 192;
    gfx_rect(0, top, GFX_WIDTH, 1, INK_BLACK);
    gfx_text(12, top + 23, &FONT_18, INK_BLACK, ALIGN_LEFT, tr("7-Day Forecast"));
    const int32_t today = day_records_day_number(c->now, s->utc_offset_s);
    for (int i = 0; i < f->day_count; i++) {
        const forecast_day_t *d = &f->days[i];
        const int width = GFX_WIDTH / FORECAST_DAYS, x = i * width + width / 2;
        // 1970-01-01 was a Thursday (4, counting from Sunday).
        const char *name = d->day == today ? tr("Today") : i18n_weekday((int)(((d->day + 4) % 7 + 7) % 7));
        gfx_text_fit(x, top + 52, width - 4, &FONT_18, INK_BLACK, ALIGN_CENTER, name);
        weather_icon_draw(x, top + 88, (forecast_icon_t)d->icon);
        text_forecast_temp(d->high_f, text, sizeof(text));
        gfx_text(x, top + 142, &FONT_24, INK_BLACK, ALIGN_CENTER, text);
        text_forecast_temp(d->low_f, text, sizeof(text));
        gfx_text(x, top + 168, &FONT_18, INK_BLUE, ALIGN_CENTER, text);
        wind_text(d->wind_mph, d->wind_dir, true, text, sizeof(text));
        gfx_text_fit(x, top + 190, width - 4, &FONT_15, INK_BLACK, ALIGN_CENTER, text);
    }

    if (f->source == FORECAST_SOURCE_NWS) {
        snprintf(text, sizeof(text), "%s: National Weather Service", tr("Forecast Source"));
    } else {
        const char *model = NULL;
        for (size_t i = 0; i < sizeof(MODEL_NAMES) / sizeof(MODEL_NAMES[0]); i++) {
            if (strcmp(f->model, MODEL_NAMES[i][0]) == 0) model = MODEL_NAMES[i][1];
        }
        snprintf(text, sizeof(text), "%s: Open-Meteo.com%s%s (CC BY 4.0)", tr("Forecast Source"), model ? ", " : "",
                 model ? model : "");
    }
    gfx_rect(0, GFX_HEIGHT - 22, GFX_WIDTH, 1, INK_BLACK);
    gfx_text_fit(12, GFX_HEIGHT - 6, GFX_WIDTH - 24, &FONT_15, INK_BLACK, ALIGN_LEFT, text);
}
