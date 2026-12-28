// seeed_studio/indicator/main/ui/wind_direction_view.h
// Purpose:
//   The Wind Direction history chart's body: a strip of arrows along the last 24 hours
//   (coloured by wind speed) and a compass dial that follows the arrow you touch. Used by
//   ui/history_chart.c in place of the line chart, because a bearing wraps at north and a line
//   through 350 and 10 degrees misleads. Port of ios/.../Views/WindDirectionViews.swift.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stddef.h>

#include "lvgl.h"
#include "net/sensecap_client.h"

// Builds the arrow strip, compass, readout and speed legend inside `parent`, showing the
// newest reading until the strip is touched. The arrows point per storage/wind_arrow_store.h
// (read once, here). Must be called from the LVGL task.
// parent: the container to fill; must not be NULL. It should be a column the view can fill.
// directions/direction_count: Wind Direction readings (degrees), ascending by time. The
//   pointed-to array must stay valid for as long as the view exists (the chart screen's
//   static buffers do).
// speeds/speed_count: Wind Speed readings (m/s), ascending by time, or NULL/0 when none are
//   cached (the arrows are then grey). Same lifetime rule as directions.
// Returns: nothing (void). With no direction readings it shows an empty strip.
void wind_direction_view_create(lv_obj_t *parent, const sensecap_history_point_t *directions, size_t direction_count,
                                const sensecap_history_point_t *speeds, size_t speed_count);
