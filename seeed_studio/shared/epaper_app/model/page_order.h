// seeed_studio/shared/epaper_app/model/page_order.h
// Purpose:
//   The order the user wants the pages in.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stdint.h>

// Pages that can be moved: page_t values 0 to PAGE_ORDER_COUNT - 1. The page
// after them, About, always comes last.
#define PAGE_ORDER_COUNT 4

// The pages in the order the buttons go through them, before About.
typedef struct {
    uint8_t page[PAGE_ORDER_COUNT]; // page_t values, each at most once
    uint8_t count;                  // how many there are: PAGE_ORDER_COUNT, or fewer from page_order_small()
} page_order_t;

// The order before the user chooses one, that of page_t.
// Takes no arguments. Returns: that order.
page_order_t page_order_default(void);

// The pages of a small screen, which can't be changed: the Dashboard, the other
// readings (in the Station page's place) and the Forecast. It has no Charts.
// Takes no arguments. Returns: that order.
page_order_t page_order_small(void);

// Whether an order has every page exactly once. order: must not be NULL. Returns: true if so.
bool page_order_valid(const page_order_t *order);

// Reads a saved order. text: one digit for each page, first to last; must not
// be NULL. Returns: the order, or the default one if the text isn't valid.
page_order_t page_order_parse(const char *text);

// Writes an order in the form page_order_parse() reads.
// order: must be valid. out: receives it. Returns: nothing (void).
void page_order_format(const page_order_t *order, char out[PAGE_ORDER_COUNT + 1]);

// Where a page comes. order: must be valid. page: a page_t.
// Returns: 0..order->count, the last for About.
int page_order_position(const page_order_t *order, int page);

// The page some button presses away, going round at either end.
// order: must be valid. page: the current page_t. turn: pages to move, negative
// for back. Returns: the new page_t.
int page_order_turn(const page_order_t *order, int page, int turn);
