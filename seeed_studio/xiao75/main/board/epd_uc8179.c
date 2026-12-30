// seeed_studio/xiao75/main/board/epd_uc8179.c
// Purpose:
//   Implementation of board/epd_uc8179.h for the 7.5-inch, 800x480, black-and-white
//   panel (GDEY075T7, UC8179 controller) on Seeed's XIAO ePaper display board.
//   The command sequence follows Waveshare's epd7in5_V2.py (MIT).
// Copyright (c) 2026 David Mercer
// Copyright (c) Waveshare team
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 AND MIT
// Commercial use or distribution of David Mercer's part requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "board/epd_uc8179.h"

#include <string.h>

#include "board/board_pins.h"
#include "driver/spi_master.h"
#include "esp_attr.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ui/gfx.h"

// Log tag.
static const char *TAG = "epd";
// SPI clock, Hz.
#define SPI_HZ (4 * 1000 * 1000)
// Bytes of one row, a bit a pixel.
#define ROW_BYTES (GFX_WIDTH / 8)
// Time for the panel's supply to settle once switched on, ms.
#define POWER_SETTLE_MS 10
// Reset pulse, and the pause after it, ms.
#define RESET_LOW_MS 2
#define RESET_WAIT_MS 20
// Longest waits for the panel, ms: for power changes, and for a refresh.
#define POWER_TIMEOUT_MS 5000
#define REFRESH_TIMEOUT_MS 20000
// How often the busy line is checked, ms.
#define BUSY_POLL_MS 10

// Commands used below.
#define CMD_POWER_OFF 0x02
#define CMD_POWER_ON 0x04
#define CMD_DEEP_SLEEP 0x07
#define CMD_OLD_PICTURE 0x10 // what the panel is taken to show: here the new picture inverted
#define CMD_REFRESH 0x12
#define CMD_NEW_PICTURE 0x13 // 1 is black
#define CMD_BORDER 0x50      // border and data interval
#define CMD_STATUS 0x71      // makes the busy line current

// Start-up settings before power on: each entry is the command, its data length,
// then the data.
static const uint8_t BEFORE_POWER[] = {
    0x06, 4, 0x17, 0x17, 0x28, 0x17, // booster soft start
    0x01, 4, 0x07, 0x07, 0x28, 0x17, // supply voltages
};
// Settings once the power is on, in the same form.
static const uint8_t AFTER_POWER[] = {
    0x00, 1, 0x1F, // panel: black and white, waveform from its own memory
    0x61, 4, GFX_WIDTH >> 8, GFX_WIDTH & 0xFF, GFX_HEIGHT >> 8, GFX_HEIGHT & 0xFF, // resolution
    0x15, 1, 0x00, // single SPI
    CMD_BORDER, 2, 0x10, 0x07,
    0x60, 1, 0x22, // gate and source timing
};

// The panel's SPI device; NULL until the first picture.
static spi_device_handle_t s_spi;
// Outgoing bytes, in memory the SPI hardware can reach.
static DMA_ATTR uint8_t s_row[ROW_BYTES];

// Sets up the pins and the SPI bus, once per boot. Takes no arguments.
// Returns: ESP_OK or the driver's error.
static esp_err_t bus_init(void)
{
    if (s_spi != NULL) return ESP_OK;
    const gpio_config_t outputs = {
        .pin_bit_mask = 1ULL << PIN_EPD_CS | 1ULL << PIN_EPD_DC | 1ULL << PIN_EPD_RESET | 1ULL << PIN_EPD_POWER,
        .mode = GPIO_MODE_OUTPUT,
    };
    // Pulled down, so a panel that isn't connected reads as busy.
    const gpio_config_t busy = {
        .pin_bit_mask = 1ULL << PIN_EPD_BUSY,
        .mode = GPIO_MODE_INPUT,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
    };
    const spi_bus_config_t bus = {
        .sclk_io_num = PIN_EPD_SCK,
        .mosi_io_num = PIN_EPD_MOSI,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = ROW_BYTES,
    };
    // The chip-select is driven by hand, to span a command and all its data.
    const spi_device_interface_config_t device = {.clock_speed_hz = SPI_HZ, .spics_io_num = -1, .queue_size = 1};
    ESP_RETURN_ON_ERROR(gpio_config(&outputs), TAG, "outputs");
    ESP_RETURN_ON_ERROR(gpio_config(&busy), TAG, "busy pin");
    ESP_RETURN_ON_ERROR(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO), TAG, "bus");
    esp_err_t err = spi_bus_add_device(SPI2_HOST, &device, &s_spi);
    if (err != ESP_OK) spi_bus_free(SPI2_HOST);
    return err;
}

// Sends the first bytes of s_row with the data/command line as it stands.
// length: how many, 1..ROW_BYTES. Returns: ESP_OK or the SPI error.
static esp_err_t send(size_t length)
{
    spi_transaction_t transaction = {.length = length * 8, .tx_buffer = s_row};
    return spi_device_polling_transmit(s_spi, &transaction);
}

// Sends a command byte and leaves the panel selected, ready for its data.
// command: the byte. Returns: ESP_OK or the SPI error.
static esp_err_t begin(uint8_t command)
{
    gpio_set_level(PIN_EPD_CS, 0);
    gpio_set_level(PIN_EPD_DC, 0);
    s_row[0] = command;
    esp_err_t err = send(1);
    gpio_set_level(PIN_EPD_DC, 1);
    return err;
}

// Sends a command and its data. command: the command byte.
// data/length: its data; length 0..ROW_BYTES. Returns: ESP_OK or the SPI error.
static esp_err_t command(uint8_t command, const uint8_t *data, size_t length)
{
    esp_err_t err = begin(command);
    if (err == ESP_OK && length > 0) {
        memcpy(s_row, data, length);
        err = send(length);
    }
    gpio_set_level(PIN_EPD_CS, 1);
    return err;
}

// Sends a list of settings. list/size: entries as in BEFORE_POWER.
// Returns: ESP_OK or the SPI error.
static esp_err_t settings(const uint8_t *list, size_t size)
{
    for (size_t i = 0; i < size; i += 2 + list[i + 1]) {
        ESP_RETURN_ON_ERROR(command(list[i], &list[i + 2], list[i + 1]), TAG, "setting");
    }
    return ESP_OK;
}

// Sends a whole picture, a bit a pixel.
// which: CMD_OLD_PICTURE or CMD_NEW_PICTURE. picture: as for epd_uc8179_show().
// Returns: ESP_OK or the SPI error.
static esp_err_t send_picture(uint8_t which, const uint8_t *picture)
{
    esp_err_t err = begin(which);
    for (int y = 0; y < GFX_HEIGHT && err == ESP_OK; y++) {
        gfx_row_bits(picture, y, s_row);
        if (which == CMD_OLD_PICTURE) {
            for (int i = 0; i < ROW_BYTES; i++) s_row[i] = (uint8_t)~s_row[i];
        }
        err = send(ROW_BYTES);
    }
    gpio_set_level(PIN_EPD_CS, 1);
    return err;
}

// Waits for the panel to finish. timeout_ms: longest wait.
// Returns: ESP_OK, ESP_ERR_TIMEOUT or an SPI error.
static esp_err_t wait_ready(int timeout_ms)
{
    const int64_t start = esp_timer_get_time();
    do {
        // First, so the panel has time to pull the line low.
        vTaskDelay(pdMS_TO_TICKS(BUSY_POLL_MS) + 1);
        ESP_RETURN_ON_ERROR(command(CMD_STATUS, NULL, 0), TAG, "status");
        if (gpio_get_level(PIN_EPD_BUSY) != 0) {
            ESP_LOGI(TAG, "ready after %d ms", (int)((esp_timer_get_time() - start) / 1000));
            return ESP_OK;
        }
    } while (esp_timer_get_time() - start < timeout_ms * 1000LL);
    ESP_LOGE(TAG, "still busy after %d ms", timeout_ms);
    return ESP_ERR_TIMEOUT;
}

// Powers and resets the panel, and sends its settings. Takes no arguments.
// Returns: ESP_OK, ESP_ERR_TIMEOUT or an SPI error.
static esp_err_t start(void)
{
    gpio_set_level(PIN_EPD_CS, 1);
    gpio_set_level(PIN_EPD_RESET, 1);
    gpio_set_level(PIN_EPD_POWER, 1);
    vTaskDelay(pdMS_TO_TICKS(POWER_SETTLE_MS) + 1);
    gpio_set_level(PIN_EPD_RESET, 0);
    vTaskDelay(pdMS_TO_TICKS(RESET_LOW_MS) + 1);
    gpio_set_level(PIN_EPD_RESET, 1);
    vTaskDelay(pdMS_TO_TICKS(RESET_WAIT_MS) + 1);
    ESP_RETURN_ON_ERROR(settings(BEFORE_POWER, sizeof(BEFORE_POWER)), TAG, "setup");
    ESP_RETURN_ON_ERROR(command(CMD_POWER_ON, NULL, 0), TAG, "power on");
    ESP_RETURN_ON_ERROR(wait_ready(POWER_TIMEOUT_MS), TAG, "power on");
    return settings(AFTER_POWER, sizeof(AFTER_POWER));
}

// See epd_uc8179.h.
esp_err_t epd_uc8179_show(const uint8_t *picture)
{
    static const uint8_t BORDER_FLOATING = 0xF7, SLEEP_KEY = 0xA5;
    ESP_RETURN_ON_ERROR(bus_init(), TAG, "init");
    esp_err_t err = start();
    if (err == ESP_OK) err = send_picture(CMD_OLD_PICTURE, picture);
    if (err == ESP_OK) err = send_picture(CMD_NEW_PICTURE, picture);
    if (err == ESP_OK) err = command(CMD_REFRESH, NULL, 0);
    if (err == ESP_OK) err = wait_ready(REFRESH_TIMEOUT_MS);
    // Power down whatever happened: the panel mustn't be left with its high
    // voltages on.
    esp_err_t off = command(CMD_BORDER, &BORDER_FLOATING, 1);
    if (off == ESP_OK) off = command(CMD_POWER_OFF, NULL, 0);
    if (off == ESP_OK) off = wait_ready(POWER_TIMEOUT_MS);
    if (off == ESP_OK) off = command(CMD_DEEP_SLEEP, &SLEEP_KEY, 1);
    // Low before the supply goes, so the lines don't power the panel.
    gpio_set_level(PIN_EPD_CS, 0);
    gpio_set_level(PIN_EPD_DC, 0);
    gpio_set_level(PIN_EPD_RESET, 0);
    gpio_set_level(PIN_EPD_POWER, 0);
    return err != ESP_OK ? err : off;
}
