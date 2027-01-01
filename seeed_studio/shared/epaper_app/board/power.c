// seeed_studio/shared/epaper_app/board/power.c
// Purpose:
//   Implementation of board/power.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "board/power.h"

#include "board/buttons.h"
#include "driver/rtc_io.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "model/sensor_math.h"

// Log tag.
static const char *TAG = "power";
// ADC input behind the battery's divider (GPIO 1 on ADC1).
#define BATTERY_CHANNEL ADC_CHANNEL_0
// Battery voltage over ADC voltage.
#define BATTERY_DIVIDER 2
// Time for the divider to settle once switched on, ms.
#define BATTERY_SETTLE_MS 10
// Readings averaged.
#define BATTERY_SAMPLES 8
// The value of s_always_on that means on. Any value no power-up is likely to leave.
#define ALWAYS_ON_MARK 0x616C776Fu
// Longest wait for buttons to be let go before sleeping, ms.
#define RELEASE_TIMEOUT_MS 5000

// ALWAYS_ON_MARK if power_set_always_on() said so. Kept through a restart after
// a fault, which looks at it before the saved settings are loaded; after other
// starts it may hold anything until they are.
static RTC_NOINIT_ATTR uint32_t s_always_on;
// The device; set by power_init().
static const board_t *s_board;

// See power.h.
void power_init(const board_t *board)
{
    s_board = board;
    if (board->battery_enable == GPIO_NUM_NC) return;
    const gpio_config_t output = {.pin_bit_mask = 1ULL << board->battery_enable, .mode = GPIO_MODE_OUTPUT};
    gpio_set_level(board->battery_enable, 0);
    ESP_ERROR_CHECK(gpio_config(&output));
}

// Reads the ADC. adc: an ADC1 handle.
// Returns: the battery voltage in mV, or 0 on failure.
static int battery_millivolts(adc_oneshot_unit_handle_t adc)
{
    const adc_oneshot_chan_cfg_t channel = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
    const adc_cali_curve_fitting_config_t calibration = {
        .unit_id = ADC_UNIT_1,
        .chan = BATTERY_CHANNEL,
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    adc_cali_handle_t cali;
    if (adc_oneshot_config_channel(adc, BATTERY_CHANNEL, &channel) != ESP_OK) return 0;
    if (adc_cali_create_scheme_curve_fitting(&calibration, &cali) != ESP_OK) return 0;
    int total = 0, good = 0;
    for (int i = 0; i < BATTERY_SAMPLES; i++) {
        int raw, mv;
        if (adc_oneshot_read(adc, BATTERY_CHANNEL, &raw) != ESP_OK) continue;
        if (adc_cali_raw_to_voltage(cali, raw, &mv) != ESP_OK) continue;
        total += mv;
        good++;
    }
    adc_cali_delete_scheme_curve_fitting(cali);
    return good ? total / good * BATTERY_DIVIDER : 0;
}

// See power.h.
int power_battery_percent(void)
{
    if (s_board->battery_enable == GPIO_NUM_NC) return -1;
    adc_oneshot_unit_handle_t adc;
    const adc_oneshot_unit_init_cfg_t unit = {.unit_id = ADC_UNIT_1};
    if (adc_oneshot_new_unit(&unit, &adc) != ESP_OK) return -1;
    gpio_set_level(s_board->battery_enable, 1);
    vTaskDelay(pdMS_TO_TICKS(BATTERY_SETTLE_MS) + 1);
    int mv = battery_millivolts(adc);
    gpio_set_level(s_board->battery_enable, 0);
    adc_oneshot_del_unit(adc);
    ESP_LOGD(TAG, "battery %d mV", mv);
    return battery_percent(mv);
}

// See power.h.
bool power_supplied(void)
{
    return s_board->supplied();
}

// See power.h.
bool power_always_on(void)
{
    return s_board->profile->always_on_option && s_always_on == ALWAYS_ON_MARK;
}

// See power.h.
bool power_on_usb(void)
{
    return power_always_on() || power_supplied();
}

// See power.h.
void power_set_always_on(bool on)
{
    s_always_on = on ? ALWAYS_ON_MARK : 0;
}

// See power.h.
_Noreturn void power_sleep(long seconds)
{
    const gpio_num_t buttons[] = {s_board->button_green, s_board->button_left, s_board->button_right};
    for (int waited = 0; buttons_any_down() && waited < RELEASE_TIMEOUT_MS; waited += 20) vTaskDelay(pdMS_TO_TICKS(20));
    buttons_led(false);

    uint64_t mask = 0;
    for (int i = 0; i < 3; i++) {
        if (buttons[i] == GPIO_NUM_NC) continue;
        // A stuck button would wake the chip at once, over and over.
        if (gpio_get_level(buttons[i]) == 0) continue;
        mask |= 1ULL << buttons[i];
        // The sleep code holds these pads, so the pull-ups stay on.
        rtc_gpio_pullup_en(buttons[i]);
        rtc_gpio_pulldown_dis(buttons[i]);
    }
    if (mask != 0) ESP_ERROR_CHECK(esp_sleep_enable_ext1_wakeup_io(mask, ESP_EXT1_WAKEUP_ANY_LOW));
    // With every button stuck, still wake eventually.
    if (seconds <= 0 && mask == 0) seconds = 60 * 60;
    if (seconds > 0) ESP_ERROR_CHECK(esp_sleep_enable_timer_wakeup((uint64_t)seconds * 1000000));
    ESP_LOGI(TAG, "sleeping for %ld s", seconds);
    esp_deep_sleep_start();
}
