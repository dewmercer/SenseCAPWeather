// seeed_studio/shared/epaper_app/ui/weather_icon.c
// Purpose:
//   Implementation of ui/weather_icon.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "ui/weather_icon.h"

#include <math.h>

#include "ui/gfx.h"

// Pi; not guaranteed by strict C11's math.h.
#define PI 3.14159265358979

// A sun: yellow with a black outline and rays. cx, cy: centre. r: radius.
static void sun(int cx, int cy, int r)
{
    for (int i = 0; i < 8; i++) {
        double c = cos(i * PI / 4), s = sin(i * PI / 4);
        gfx_line(cx + (int)lround(c * (r + 5)), cy + (int)lround(s * (r + 5)), cx + (int)lround(c * (r + 9)),
                 cy + (int)lround(s * (r + 9)), 3, INK_BLACK);
    }
    gfx_disc(cx, cy, r + 2, INK_BLACK);
    gfx_disc(cx, cy, r, INK_YELLOW);
}

// A crescent moon: yellow with a black outline. cx, cy: centre. r: radius.
static void moon(int cx, int cy, int r)
{
    const int bite_x = cx + r / 2 + 1, bite_y = cy - r / 3;
    for (int y = -r - 2; y <= r + 2; y++) {
        for (int x = -r - 2; x <= r + 2; x++) {
            int dx = cx + x - bite_x, dy = cy + y - bite_y;
            double outer = sqrt(x * x + y * y), bite = sqrt(dx * dx + dy * dy);
            if (outer > r + 2 || bite < r - 2) continue;
            gfx_pixel(cx + x, cy + y, outer <= r && bite >= r ? INK_YELLOW : INK_BLACK);
        }
    }
}

// A cloud, white with a black outline. cx, cy: centre of its body.
static void cloud(int cx, int cy)
{
    // The same shape twice: grown by two pixels in black, then in white.
    for (int pass = 0; pass < 2; pass++) {
        const int g = pass ? 0 : 2;
        const ink_t ink = pass ? INK_WHITE : INK_BLACK;
        gfx_disc(cx - 12, cy + 2, 8 + g, ink);
        gfx_disc(cx - 2, cy - 5, 11 + g, ink);
        gfx_disc(cx + 12, cy + 1, 9 + g, ink);
        gfx_rect(cx - 12, cy + 2 - g, 25, 9 + 2 * g, ink);
    }
}

// See weather_icon.h.
void weather_icon_draw(int cx, int cy, forecast_icon_t icon)
{
    switch (icon) {
    case FORECAST_ICON_SUN:
        sun(cx, cy, 11);
        return;
    case FORECAST_ICON_MOON:
        moon(cx, cy, 15);
        return;
    case FORECAST_ICON_CLOUD_SUN:
        sun(cx + 9, cy - 8, 9);
        cloud(cx - 2, cy + 6);
        return;
    case FORECAST_ICON_CLOUD_MOON:
        moon(cx + 11, cy - 9, 11);
        cloud(cx - 2, cy + 6);
        return;
    case FORECAST_ICON_CLOUD:
        cloud(cx, cy);
        return;
    case FORECAST_ICON_FOG:
        cloud(cx, cy - 8);
        for (int i = 0; i < 3; i++) gfx_rect(cx - 20 + 4 * (i % 2), cy + 8 + i * 5, 36, 2, INK_BLACK);
        return;
    case FORECAST_ICON_RAIN:
        cloud(cx, cy - 7);
        for (int i = -1; i <= 1; i++) gfx_line(cx + i * 11 + 3, cy + 10, cx + i * 11 - 1, cy + 19, 3, INK_BLUE);
        return;
    case FORECAST_ICON_SNOW:
        cloud(cx, cy - 7);
        for (int i = -1; i <= 1; i++) {
            int x = cx + i * 12, y = cy + 14 + (i == 0 ? 3 : 0);
            gfx_line(x - 4, y, x + 4, y, 1, INK_BLUE);
            gfx_line(x - 2, y - 4, x + 2, y + 4, 1, INK_BLUE);
            gfx_line(x + 2, y - 4, x - 2, y + 4, 1, INK_BLUE);
        }
        return;
    case FORECAST_ICON_STORM: {
        const float x = (float)cx, y = (float)cy;
        const float outline[] = {x - 1, y - 1, x + 11, y - 1, x + 5, y + 7, x + 12, y + 7, x - 6, y + 24, x - 1, y + 12, x - 8, y + 12};
        const float bolt[] = {x + 1, y + 1, x + 7, y + 1, x + 1, y + 9, x + 7, y + 9, x - 2, y + 18, x + 2, y + 10, x - 4, y + 10};
        cloud(cx, cy - 7);
        gfx_polygon(outline, 7, INK_BLACK);
        gfx_polygon(bolt, 7, INK_YELLOW);
        return;
    }
    }
}
