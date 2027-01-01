// seeed_studio/shared/epaper_app/board/buttons.c
// Purpose:
//   Implementation of board/buttons.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "board/buttons.h"

#include "driver/rtc_io.h"
#include "esp_err.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

// Level changes closer together than this are contact bounce, microseconds.
#define DEBOUNCE_US 30000
// Presses remembered while the app is busy; more are dropped.
#define QUEUE_LENGTH 8
// How long after a left or right press another still joins it, ms.
#define TURN_SETTLE_MS 700
// How often a held green button is checked, ms.
#define HOLD_POLL_MS 20

// A button's pin, meaning and last level change.
typedef struct {
    gpio_num_t pin;       // its GPIO
    button_t button;      // what it means
    int64_t last_edge_us; // esp_timer time of the last change; written by the interrupt
} button_state_t;

// Number of buttons.
#define BUTTON_COUNT 3
// The buttons. Only last_edge_us changes after buttons_init().
static button_state_t s_buttons[BUTTON_COUNT];
// The pins of the green button and the LED; set by buttons_init().
static gpio_num_t s_green, s_led;
// Whether there's no other button; set by buttons_init().
static bool s_only_green;
// Presses not yet taken, as button_t values.
static QueueHandle_t s_presses;

// Interrupt handler for both edges of one button.
// arg: its button_state_t. Returns: nothing (void).
static void on_edge(void *arg)
{
    button_state_t *state = arg;
    int64_t now = esp_timer_get_time();
    bool settled = now - state->last_edge_us > DEBOUNCE_US;
    state->last_edge_us = now;
    if (!settled || gpio_get_level(state->pin) != 0) return;
    BaseType_t woken = pdFALSE;
    if (xQueueSendFromISR(s_presses, &state->button, &woken) == pdTRUE) gpio_set_level(s_led, 0);
    portYIELD_FROM_ISR(woken);
}

// See buttons.h.
void buttons_init(const board_t *board)
{
    s_buttons[0] = (button_state_t){board->button_left, BUTTON_LEFT, 0};
    s_buttons[1] = (button_state_t){board->button_right, BUTTON_RIGHT, 0};
    s_buttons[2] = (button_state_t){board->button_green, BUTTON_GREEN, 0};
    s_green = board->button_green;
    s_led = board->led;
    s_only_green = board->button_left == GPIO_NUM_NC && board->button_right == GPIO_NUM_NC;
    s_presses = xQueueCreate(QUEUE_LENGTH, sizeof(button_t));
    configASSERT(s_presses != NULL);
    gpio_set_level(s_led, 1);
    const gpio_config_t led = {.pin_bit_mask = 1ULL << s_led, .mode = GPIO_MODE_OUTPUT};
    ESP_ERROR_CHECK(gpio_config(&led));

    uint64_t woke = esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT1 ? esp_sleep_get_ext1_wakeup_status() : 0;
    ESP_ERROR_CHECK(gpio_install_isr_service(0));
    for (size_t i = 0; i < BUTTON_COUNT; i++) {
        if (s_buttons[i].pin == GPIO_NUM_NC) continue;
        // Deep sleep leaves the pad held by the RTC controller.
        rtc_gpio_hold_dis(s_buttons[i].pin);
        rtc_gpio_deinit(s_buttons[i].pin);
        const gpio_config_t input = {
            .pin_bit_mask = 1ULL << s_buttons[i].pin,
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_ENABLE,
            .intr_type = GPIO_INTR_ANYEDGE,
        };
        if (woke & 1ULL << s_buttons[i].pin) {
            buttons_led(true);
            xQueueSend(s_presses, &s_buttons[i].button, 0);
        }
        s_buttons[i].last_edge_us = esp_timer_get_time();
        ESP_ERROR_CHECK(gpio_config(&input));
        ESP_ERROR_CHECK(gpio_isr_handler_add(s_buttons[i].pin, on_edge, &s_buttons[i]));
    }
}

// See buttons.h.
button_t buttons_next(uint32_t wait_ms)
{
    button_t button;
    if (xQueueReceive(s_presses, &button, pdMS_TO_TICKS(wait_ms)) != pdTRUE) return BUTTON_NONE;
    if (button != BUTTON_GREEN) return button;
    for (int held = 0; gpio_get_level(s_green) == 0; held += HOLD_POLL_MS) {
        if (held >= BUTTON_HOLD_MS) return BUTTON_GREEN_HELD;
        vTaskDelay(pdMS_TO_TICKS(HOLD_POLL_MS));
    }
    if (s_only_green) {
        buttons_wait(TURN_SETTLE_MS); // so a run of presses makes one redraw
        return BUTTON_RIGHT;
    }
    return BUTTON_GREEN;
}

// See buttons.h.
int buttons_turns(void)
{
    int turns = 0;
    TickType_t wait = 0;
    for (button_t button; xQueuePeek(s_presses, &button, wait) == pdTRUE && button != BUTTON_GREEN;) {
        xQueueReceive(s_presses, &button, 0);
        turns += button == BUTTON_RIGHT ? 1 : -1;
        wait = pdMS_TO_TICKS(TURN_SETTLE_MS);
    }
    return turns;
}

// See buttons.h.
bool buttons_wait(uint32_t wait_ms)
{
    button_t button;
    return xQueuePeek(s_presses, &button, pdMS_TO_TICKS(wait_ms)) == pdTRUE;
}

// See buttons.h.
bool buttons_any_down(void)
{
    for (size_t i = 0; i < BUTTON_COUNT; i++) {
        if (s_buttons[i].pin != GPIO_NUM_NC && gpio_get_level(s_buttons[i].pin) == 0) return true;
    }
    return false;
}

// See buttons.h.
void buttons_led(bool on)
{
    gpio_set_level(s_led, on ? 0 : 1);
}
