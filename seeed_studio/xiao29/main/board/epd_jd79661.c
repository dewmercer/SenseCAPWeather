// seeed_studio/xiao29/main/board/epd_jd79661.c
// Purpose:
//   Implementation of board/epd_jd79661.h for the 2.9-inch, 128x296, four-colour
//   panel (GDEY029F51, JD79661 controller) on Seeed's ePaper Driver Board for XIAO.
//   The command sequence follows Adafruit_EPD's Adafruit_JD79661.cpp (MIT), with
//   this panel's size.
// Copyright (c) 2026 David Mercer
// Copyright (c) 2025 limor fried
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 AND MIT
// Commercial use or distribution of David Mercer's part requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "board/epd_jd79661.h"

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
// The panel's own size, pixels. It's taller than it's wide, and mounted on its side.
#define PANEL_COLUMNS 128
#define PANEL_ROWS 296
// Bytes of one of its rows, two bits a pixel.
#define ROW_BYTES (PANEL_COLUMNS / 4)
// Before a reset, its pulse, and the pause after it, ms.
#define RESET_SETTLE_MS 20
#define RESET_LOW_MS 40
#define RESET_WAIT_MS 50
// Longest waits for the panel, ms: for power changes, and for a refresh, which
// takes about 25 s and longer in the cold.
#define POWER_TIMEOUT_MS 5000
#define REFRESH_TIMEOUT_MS 60000
// How often the busy line is checked, ms.
#define BUSY_POLL_MS 10

// Commands used below.
#define CMD_POWER_OFF 0x02
#define CMD_POWER_ON 0x04
#define CMD_DEEP_SLEEP 0x07
#define CMD_PICTURE 0x10
#define CMD_REFRESH 0x12

// Start-up settings: each entry is the command, its data length, then the data.
// The ones without a name aren't in the panel's public documents.
static const uint8_t SETTINGS[] = {
    0x4D, 1, 0x78,
    0x00, 2, 0x8F, 0x29,                                     // panel
    0x01, 2, 0x07, 0x00,                                     // supply voltages
    0x03, 3, 0x10, 0x54, 0x44,                               // power-off sequence
    0x06, 7, 0x05, 0x00, 0x3F, 0x0A, 0x25, 0x12, 0x1A,       // booster soft start
    0x50, 1, 0x37,                                           // border and data interval
    0x60, 2, 0x02, 0x02,                                     // gate and source timing
    0x61, 4, PANEL_COLUMNS >> 8, PANEL_COLUMNS & 0xFF, PANEL_ROWS >> 8, PANEL_ROWS & 0xFF, // resolution
    0xE7, 1, 0x1C,
    0xE3, 1, 0x22,                                           // power saving
    0xB4, 1, 0xD0,
    0xB5, 1, 0x03,
    0xE9, 1, 0x01,
    0x30, 1, 0x08,                                           // clock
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
        .pin_bit_mask = 1ULL << PIN_EPD_CS | 1ULL << PIN_EPD_DC | 1ULL << PIN_EPD_RESET,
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
    gpio_set_level(PIN_EPD_CS, 1);
    gpio_set_level(PIN_EPD_RESET, 1);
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

// Waits for the panel to finish. timeout_ms: longest wait.
// Returns: ESP_OK or ESP_ERR_TIMEOUT.
static esp_err_t wait_ready(int timeout_ms)
{
    const int64_t start = esp_timer_get_time();
    do {
        // First, so the panel has time to pull the line low.
        vTaskDelay(pdMS_TO_TICKS(BUSY_POLL_MS) + 1);
        if (gpio_get_level(PIN_EPD_BUSY) != 0) {
            ESP_LOGI(TAG, "ready after %d ms", (int)((esp_timer_get_time() - start) / 1000));
            return ESP_OK;
        }
    } while (esp_timer_get_time() - start < timeout_ms * 1000LL);
    ESP_LOGE(TAG, "still busy after %d ms", timeout_ms);
    return ESP_ERR_TIMEOUT;
}

// Resets the panel, sends its settings and switches on its high voltages. Takes
// no arguments. Returns: ESP_OK, ESP_ERR_TIMEOUT or an SPI error.
static esp_err_t start(void)
{
    gpio_set_level(PIN_EPD_CS, 1);
    gpio_set_level(PIN_EPD_RESET, 1);
    vTaskDelay(pdMS_TO_TICKS(RESET_SETTLE_MS) + 1);
    gpio_set_level(PIN_EPD_RESET, 0);
    vTaskDelay(pdMS_TO_TICKS(RESET_LOW_MS) + 1);
    gpio_set_level(PIN_EPD_RESET, 1);
    vTaskDelay(pdMS_TO_TICKS(RESET_WAIT_MS) + 1);
    ESP_RETURN_ON_ERROR(wait_ready(POWER_TIMEOUT_MS), TAG, "reset");
    for (size_t i = 0; i < sizeof(SETTINGS); i += 2 + SETTINGS[i + 1]) {
        ESP_RETURN_ON_ERROR(command(SETTINGS[i], &SETTINGS[i + 2], SETTINGS[i + 1]), TAG, "setting");
    }
    ESP_RETURN_ON_ERROR(command(CMD_POWER_ON, NULL, 0), TAG, "power on");
    return wait_ready(POWER_TIMEOUT_MS);
}

// Sends a whole picture. picture: as for epd_jd79661_show().
// Returns: ESP_OK or the SPI error.
static esp_err_t send_picture(const uint8_t *picture)
{
    esp_err_t err = begin(CMD_PICTURE);
    for (int row = 0; row < PANEL_ROWS && err == ESP_OK; row++) {
        gfx_portrait_row(picture, PANEL_ROWS, PANEL_COLUMNS, row, s_row);
        err = send(ROW_BYTES);
    }
    gpio_set_level(PIN_EPD_CS, 1);
    return err;
}

// See epd_jd79661.h.
esp_err_t epd_jd79661_show(const uint8_t *picture)
{
    static const uint8_t ZERO = 0x00, SLEEP_KEY = 0xA5;
    ESP_RETURN_ON_ERROR(bus_init(), TAG, "init");
    esp_err_t err = start();
    if (err == ESP_OK) err = send_picture(picture);
    if (err == ESP_OK) err = command(CMD_REFRESH, &ZERO, 1);
    if (err == ESP_OK) err = wait_ready(REFRESH_TIMEOUT_MS);
    // Power down whatever happened: the panel mustn't be left with its high
    // voltages on. Each step is tried even if the one before failed.
    esp_err_t off = command(CMD_POWER_OFF, &ZERO, 1);
    const esp_err_t idle = wait_ready(POWER_TIMEOUT_MS);
    const esp_err_t sleep = command(CMD_DEEP_SLEEP, &SLEEP_KEY, 1);
    if (off == ESP_OK) off = idle != ESP_OK ? idle : sleep;
    return err != ESP_OK ? err : off;
}
