// seeed_studio/shared/epaper_app/model/page_order.c
// Purpose:
//   Implementation of model/page_order.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "model/page_order.h"

#include <string.h>

// See page_order.h.
page_order_t page_order_default(void)
{
    page_order_t order = {.count = PAGE_ORDER_COUNT};
    for (int i = 0; i < PAGE_ORDER_COUNT; i++) order.page[i] = (uint8_t)i;
    return order;
}

// See page_order.h. By number, as the names are in ui/pages.h, which checks them.
page_order_t page_order_small(void)
{
    return (page_order_t){.page = {0, 3, 1}, .count = 3};
}

// See page_order.h.
bool page_order_valid(const page_order_t *order)
{
    unsigned seen = 0;
    for (int i = 0; i < PAGE_ORDER_COUNT; i++) {
        if (order->page[i] >= PAGE_ORDER_COUNT) return false;
        seen |= 1U << order->page[i];
    }
    return seen == (1U << PAGE_ORDER_COUNT) - 1;
}

// See page_order.h.
page_order_t page_order_parse(const char *text)
{
    page_order_t order = {.count = PAGE_ORDER_COUNT};
    if (strlen(text) != PAGE_ORDER_COUNT) return page_order_default();
    for (int i = 0; i < PAGE_ORDER_COUNT; i++) order.page[i] = (uint8_t)(text[i] - '0');
    return page_order_valid(&order) ? order : page_order_default();
}

// See page_order.h.
void page_order_format(const page_order_t *order, char out[PAGE_ORDER_COUNT + 1])
{
    for (int i = 0; i < PAGE_ORDER_COUNT; i++) out[i] = (char)('0' + order->page[i]);
    out[PAGE_ORDER_COUNT] = '\0';
}

// See page_order.h.
int page_order_position(const page_order_t *order, int page)
{
    int position = 0;
    while (position < order->count && order->page[position] != page) position++;
    return position;
}

// See page_order.h.
int page_order_turn(const page_order_t *order, int page, int turn)
{
    const int count = order->count + 1;
    const int position = ((page_order_position(order, page) + turn) % count + count) % count;
    return position < order->count ? order->page[position] : PAGE_ORDER_COUNT;
}
