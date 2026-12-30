// seeed_studio/reterminal/main/board/epd_ed2208.c
// Purpose:
//   Implementation of board/epd_ed2208.h for the reTerminal's panel. The command sequence is ported from Zephyr's
//   drivers/display/display_ed2208_gca.c (Apache-2.0).
// Copyright (c) 2026 David Mercer
// Copyright (c) 2026 The Zephyr Project Contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 AND Apache-2.0
// Commercial use or distribution of David Mercer's part requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "board/epd_ed2208.h"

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
// SPI clock, Hz; the rate Zephyr's board file sets.
#define SPI_HZ (4 * 1000 * 1000)
// Bytes sent at a time, through internal memory because the picture is in PSRAM.
#define CHUNK_BYTES 4096
// Reset pulse, and the pause after it, ms.
#define RESET_LOW_MS 20
#define RESET_WAIT_MS 10
// Longest waits for the panel, ms: for power changes, and for a refresh.
#define POWER_TIMEOUT_MS 5000
#define REFRESH_TIMEOUT_MS 40000
// How often the busy line is checked, ms.
#define BUSY_POLL_MS 10

// Commands used below.
#define CMD_POWER_OFF 0x02
#define CMD_POWER_ON 0x04
#define CMD_DEEP_SLEEP 0x07
#define CMD_WRITE_PICTURE 0x10
#define CMD_REFRESH 0x12

// Start-up settings, as in Waveshare's epd7in3e.py for the same type of panel.
// A refresh takes 28.9 s with these and 33.6 s with Zephyr's. A clock of 0x08,
// which Seeed's library also uses, is no faster.
// Each entry is the command, its data length, then the data.
static const uint8_t SETUP[] = {
    0xAA, 6, 0x49, 0x55, 0x20, 0x08, 0x09, 0x18, // unlock the command set
    0x01, 1, 0x3F,                               // supply voltages
    0x00, 2, 0x5F, 0x69,                         // panel settings
    0x03, 4, 0x00, 0x54, 0x00, 0x44,             // power-off sequence
    0x05, 4, 0x40, 0x1F, 0x1F, 0x2C,             // booster, phase 1
    0x06, 4, 0x6F, 0x1F, 0x17, 0x49,             // booster, phase 2
    0x08, 4, 0x6F, 0x1F, 0x1F, 0x22,             // booster, phase 3
    0x30, 1, 0x03,                               // clock
    0x50, 1, 0x3F,                               // border and data interval
    0x60, 2, 0x02, 0x00,                         // gate and source timing
    0x61, 4, GFX_WIDTH >> 8, GFX_WIDTH & 0xFF, GFX_HEIGHT >> 8, GFX_HEIGHT & 0xFF, // resolution
    0x84, 1, 0x01,                               // reserved
    0xE3, 1, 0x2F,                               // power saving
};

// The panel's SPI device; NULL until the first picture.
static spi_device_handle_t s_spi;
// Outgoing bytes, in memory the SPI hardware can reach.
static DMA_ATTR uint8_t s_chunk[CHUNK_BYTES];

// Sets up the pins and the SPI bus, once per boot. Takes no arguments.
// Returns: ESP_OK or the driver's error.
static esp_err_t bus_init(void)
{
    if (s_spi != NULL) return ESP_OK;
    gpio_set_level(PIN_EPD_CS, 1);
    gpio_set_level(PIN_EPD_RESET, 1);
    const gpio_config_t outputs = {
        .pin_bit_mask = 1ULL << PIN_EPD_CS | 1ULL << PIN_EPD_DC | 1ULL << PIN_EPD_RESET,
        .mode = GPIO_MODE_OUTPUT,
    };
    const gpio_config_t busy = {
        .pin_bit_mask = 1ULL << PIN_EPD_BUSY,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    const spi_bus_config_t bus = {
        .sclk_io_num = PIN_EPD_SCK,
        .mosi_io_num = PIN_EPD_MOSI,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = CHUNK_BYTES,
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

// Sends bytes with the data/command line as it stands.
// data/length: what to send. Returns: ESP_OK or the SPI error.
static esp_err_t send(const uint8_t *data, size_t length)
{
    while (length > 0) {
        size_t n = length < CHUNK_BYTES ? length : CHUNK_BYTES;
        memcpy(s_chunk, data, n);
        spi_transaction_t transaction = {.length = n * 8, .tx_buffer = s_chunk};
        ESP_RETURN_ON_ERROR(spi_device_polling_transmit(s_spi, &transaction), TAG, "send");
        data += n;
        length -= n;
    }
    return ESP_OK;
}

// Sends a command and its data. command: the command byte.
// data/length: its data; length may be 0. Returns: ESP_OK or the SPI error.
static esp_err_t command(uint8_t command, const uint8_t *data, size_t length)
{
    gpio_set_level(PIN_EPD_CS, 0);
    gpio_set_level(PIN_EPD_DC, 0);
    esp_err_t err = send(&command, 1);
    gpio_set_level(PIN_EPD_DC, 1);
    if (err == ESP_OK) err = send(data, length);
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

// Resets the panel and sends SETUP. Takes no arguments.
// Returns: ESP_OK, ESP_ERR_TIMEOUT or an SPI error.
static esp_err_t start(void)
{
    gpio_set_level(PIN_EPD_RESET, 0);
    vTaskDelay(pdMS_TO_TICKS(RESET_LOW_MS) + 1);
    gpio_set_level(PIN_EPD_RESET, 1);
    vTaskDelay(pdMS_TO_TICKS(RESET_WAIT_MS) + 1);
    ESP_RETURN_ON_ERROR(wait_ready(POWER_TIMEOUT_MS), TAG, "reset");
    for (size_t i = 0; i < sizeof(SETUP); i += 2 + SETUP[i + 1]) {
        ESP_RETURN_ON_ERROR(command(SETUP[i], &SETUP[i + 2], SETUP[i + 1]), TAG, "setup");
    }
    ESP_RETURN_ON_ERROR(command(CMD_POWER_ON, NULL, 0), TAG, "power on");
    return wait_ready(POWER_TIMEOUT_MS);
}

// See epd_ed2208.h.
esp_err_t epd_ed2208_show(const uint8_t *picture)
{
    static const uint8_t ZERO = 0x00, SLEEP_KEY = 0xA5;
    ESP_RETURN_ON_ERROR(bus_init(), TAG, "init");
    esp_err_t err = start();
    if (err == ESP_OK) err = command(CMD_WRITE_PICTURE, picture, GFX_BYTES);
    if (err == ESP_OK) err = command(CMD_REFRESH, &ZERO, 1);
    if (err == ESP_OK) err = wait_ready(REFRESH_TIMEOUT_MS);
    // Power down whatever happened: the panel mustn't be left with its high
    // voltages on.
    esp_err_t off = command(CMD_POWER_OFF, &ZERO, 1);
    if (off == ESP_OK) off = wait_ready(POWER_TIMEOUT_MS);
    if (off == ESP_OK) off = command(CMD_DEEP_SLEEP, &SLEEP_KEY, 1);
    return err != ESP_OK ? err : off;
}
