// seeed_studio/shared/host_tests/fake/fake_idf.h
// Purpose:
//   Just enough of ESP-IDF, on the host, to run the network, Wi-Fi and storage
//   code. Time is simulated: waiting moves the clock on at once. run.sh makes
//   headers with ESP-IDF's own names that include this one.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

// ---- What the tests use to set the scene and see what happened.

// One request, as the server saw it. Strings are "" when not sent.
typedef struct {
    char url[400], accept[64], authorization[400], user_agent[120], json[200], content_type[40];
    bool post;       // whether it was a POST
    int buffer_size; // room for one header of the reply; 0 for the default
} fake_request_t;
// Most replies queued, and most requests kept.
#define FAKE_HTTP_MAX 16
// The requests made, oldest first, and how many.
extern fake_request_t fake_requests[FAKE_HTTP_MAX];
extern int fake_request_count;
// Queues the reply to the next request without one. error: what performing it
// returns; status, body: used if that's 0 (ESP_OK). body must stay valid.
// Without a queued reply, a request fails to connect. Returns: nothing (void).
void fake_http_reply(int error, int status, const char *body);
// Milliseconds between starting NTP and its answer; negative for no answer.
extern int fake_ntp_ms;
// How often NTP was started, and the interval set, ms.
extern int fake_ntp_starts;
extern uint32_t fake_ntp_interval_ms;

// The simulated clock, ms.
extern int64_t fake_now_ms;
// Moves the clock on, with everything that falls due. ms: how far. Returns: nothing (void).
void fake_run(int64_t ms);

// Networks in range; password "" for an open one. Changing them doesn't end a connection.
typedef struct { const char *ssid, *password; } fake_network_t;
extern fake_network_t fake_networks[4];
// Ends the current connection, as when the router is switched off. Returns: nothing (void).
void fake_wifi_drop(void);
// Attempts to connect so far.
extern int fake_wifi_attempts;
// Makes this many more calls to esp_wifi_connect() fail without an event.
extern int fake_wifi_refuse;
// Whether esp_wifi_start() fails.
extern bool fake_wifi_broken;
// Whether the radio is on, and the name of the network joined, or "".
extern bool fake_wifi_on;
extern char fake_wifi_joined[33];
// The name and password saved in flash, or "".
extern char fake_wifi_saved[33], fake_wifi_saved_password[65];
// Restarts the driver as after a reset, with what's in flash, for a new process.
// ssid, password: saves this network first. Returns: nothing (void).
void fake_wifi_save(const char *ssid, const char *password);

// Makes nvs_flash_init() fail with this error until the flash is erased; 0 not to.
extern int fake_nvs_init_error;
// How often the flash was erased.
extern int fake_nvs_erased;
// How many more values can be written before writing fails; negative for no limit.
extern int fake_nvs_writes_left;
// Handles open now, and values written but not committed when their handle was closed.
extern int fake_nvs_open_handles, fake_nvs_uncommitted;
// The type of a saved value: 's' string, 'i' 32-bit, 'b' one byte, 'x' blob, or 0 if there's none.
char fake_nvs_type(const char *space, const char *key);

// ---- ESP-IDF: names, types and behaviour as there, as far as they're used.

typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL -1
#define ESP_ERR_NO_MEM 0x101
#define ESP_ERR_INVALID_ARG 0x102
#define ESP_ERR_INVALID_SIZE 0x104
#define ESP_ERR_NOT_FOUND 0x105
#define ESP_ERR_INVALID_RESPONSE 0x108
#define ESP_ERR_NVS_NOT_FOUND 0x1102
#define ESP_ERR_NVS_READ_ONLY 0x1104
#define ESP_ERR_NVS_NOT_ENOUGH_SPACE 0x1105
#define ESP_ERR_NVS_INVALID_LENGTH 0x110c
#define ESP_ERR_NVS_NO_FREE_PAGES 0x110d
#define ESP_ERR_NVS_NEW_VERSION_FOUND 0x1110
#define ESP_ERR_WIFI_NOT_STARTED 0x3002
#define ESP_ERR_HTTP_CONNECT 0x7002
const char *esp_err_to_name(esp_err_t err);
#define ESP_ERROR_CHECK(x) do { if ((x) != ESP_OK) abort(); } while (0)
#define configASSERT(x) assert(x)

// Log lines are checked by the compiler but not printed.
#define ESP_LOGE(tag, ...) do { if (0) printf(__VA_ARGS__); (void)(tag); } while (0)
#define ESP_LOGW ESP_LOGE
#define ESP_LOGI ESP_LOGE
#define ESP_LOGD ESP_LOGE

#define MALLOC_CAP_SPIRAM 0
#define heap_caps_malloc(size, caps) malloc(size)
#define heap_caps_calloc(n, size, caps) calloc(n, size)
#define heap_caps_realloc(p, size, caps) realloc(p, size)
#define heap_caps_free free
uint32_t esp_random(void);
size_t fake_strlcpy(char *to, const char *from, size_t size);
#undef strlcpy
#define strlcpy fake_strlcpy

typedef uint32_t TickType_t;
#define pdMS_TO_TICKS(ms) ((TickType_t)(ms))
#define pdTRUE 1
#define pdFALSE 0
void vTaskDelay(TickType_t ticks);
#define BIT0 1u
#define BIT1 2u
#define BIT2 4u
typedef uint32_t EventBits_t;
typedef EventBits_t *EventGroupHandle_t;
EventGroupHandle_t xEventGroupCreate(void);
EventBits_t xEventGroupSetBits(EventGroupHandle_t group, EventBits_t bits);
EventBits_t xEventGroupClearBits(EventGroupHandle_t group, EventBits_t bits);
EventBits_t xEventGroupGetBits(EventGroupHandle_t group);
EventBits_t xEventGroupWaitBits(EventGroupHandle_t group, EventBits_t bits, int clear, int all, TickType_t ticks);

// Mutexes, which only one thread ever takes here: taking one twice is a mistake.
typedef int *SemaphoreHandle_t;
#define portMAX_DELAY 0xFFFFFFFFu
SemaphoreHandle_t xSemaphoreCreateMutex(void);
int xSemaphoreTake(SemaphoreHandle_t mutex, TickType_t ticks);
int xSemaphoreGive(SemaphoreHandle_t mutex);

typedef struct fake_timer *esp_timer_handle_t;
typedef struct { void (*callback)(void *arg); void *arg; const char *name; } esp_timer_create_args_t;
esp_err_t esp_timer_create(const esp_timer_create_args_t *args, esp_timer_handle_t *timer);
esp_err_t esp_timer_start_once(esp_timer_handle_t timer, uint64_t us);
esp_err_t esp_timer_stop(esp_timer_handle_t timer);
int64_t esp_timer_get_time(void);

typedef const char *esp_event_base_t;
extern const char WIFI_EVENT[], IP_EVENT[];
enum { WIFI_EVENT_STA_START, WIFI_EVENT_STA_CONNECTED, WIFI_EVENT_STA_DISCONNECTED };
enum { IP_EVENT_STA_GOT_IP };
#define ESP_EVENT_ANY_ID -1
typedef void (*esp_event_handler_t)(void *arg, esp_event_base_t base, int32_t id, void *data);
esp_err_t esp_event_loop_create_default(void);
esp_err_t esp_event_handler_register(esp_event_base_t base, int32_t id, esp_event_handler_t handler, void *arg);

typedef struct { uint32_t addr; } esp_ip4_addr_t;
typedef struct { esp_ip4_addr_t ip, netmask, gw; } esp_netif_ip_info_t;
typedef struct { esp_netif_ip_info_t ip_info; } ip_event_got_ip_t;
#define IPSTR "%d.%d.%d.%d"
#define IP2STR(ip) (int)((ip)->addr & 255), (int)((ip)->addr >> 8 & 255), (int)((ip)->addr >> 16 & 255), (int)((ip)->addr >> 24)
esp_err_t esp_netif_init(void);
void *esp_netif_create_default_wifi_sta(void);

typedef struct { int unused; } wifi_init_config_t;
#define WIFI_INIT_CONFIG_DEFAULT() {0}
typedef enum { WIFI_AUTH_OPEN, WIFI_AUTH_WPA2_PSK = 3 } wifi_auth_mode_t;
#define WPA3_SAE_PWE_BOTH 2
typedef union {
    struct {
        uint8_t ssid[32], password[64];
        struct { wifi_auth_mode_t authmode; } threshold;
        int sae_pwe_h2e;
    } sta;
} wifi_config_t;
typedef struct { uint8_t reason; } wifi_event_sta_disconnected_t;
#define WIFI_IF_STA 0
#define WIFI_MODE_STA 1
typedef enum { WIFI_STORAGE_FLASH, WIFI_STORAGE_RAM } wifi_storage_t;
esp_err_t esp_wifi_init(const wifi_init_config_t *config);
esp_err_t esp_wifi_set_mode(int mode);
esp_err_t esp_wifi_start(void);
esp_err_t esp_wifi_stop(void);
esp_err_t esp_wifi_connect(void);
esp_err_t esp_wifi_disconnect(void);
esp_err_t esp_wifi_set_storage(wifi_storage_t storage);
esp_err_t esp_wifi_set_config(int interface, wifi_config_t *config);
esp_err_t esp_wifi_get_config(int interface, wifi_config_t *config);
esp_err_t esp_wifi_restore(void);

typedef struct { const char *server; void (*sync_cb)(struct timeval *now); } esp_sntp_config_t;
#define ESP_NETIF_SNTP_DEFAULT_CONFIG(name) {.server = name}
esp_err_t esp_netif_sntp_init(const esp_sntp_config_t *config);
esp_err_t esp_netif_sntp_sync_wait(TickType_t ticks);
void esp_sntp_set_sync_interval(uint32_t ms);

typedef enum { HTTP_METHOD_GET, HTTP_METHOD_POST } esp_http_client_method_t;
typedef enum { HTTP_EVENT_ON_CONNECTED, HTTP_EVENT_ON_DATA, HTTP_EVENT_ON_FINISH } esp_http_client_event_id_t;
typedef struct { esp_http_client_event_id_t event_id; void *user_data, *data; int data_len; } esp_http_client_event_t;
typedef struct {
    const char *url, *user_agent;
    esp_http_client_method_t method;
    int timeout_ms, buffer_size;
    esp_err_t (*event_handler)(esp_http_client_event_t *event);
    void *user_data;
    esp_err_t (*crt_bundle_attach)(void *conf);
} esp_http_client_config_t;
typedef struct fake_client *esp_http_client_handle_t;
esp_err_t esp_crt_bundle_attach(void *conf);
esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t *config);
esp_err_t esp_http_client_set_method(esp_http_client_handle_t client, esp_http_client_method_t method);
esp_err_t esp_http_client_set_header(esp_http_client_handle_t client, const char *name, const char *value);
esp_err_t esp_http_client_set_post_field(esp_http_client_handle_t client, const char *data, int length);
esp_err_t esp_http_client_perform(esp_http_client_handle_t client);
int esp_http_client_get_status_code(esp_http_client_handle_t client);
esp_err_t esp_http_client_cleanup(esp_http_client_handle_t client);
int mbedtls_base64_encode(unsigned char *out, size_t size, size_t *length, const unsigned char *in, size_t in_length);

typedef int nvs_handle_t;
typedef enum { NVS_READONLY, NVS_READWRITE } nvs_open_mode_t;
esp_err_t nvs_flash_init(void);
esp_err_t nvs_flash_erase(void);
esp_err_t nvs_open(const char *space, nvs_open_mode_t mode, nvs_handle_t *handle);
void nvs_close(nvs_handle_t handle);
esp_err_t nvs_commit(nvs_handle_t handle);
esp_err_t nvs_get_str(nvs_handle_t handle, const char *key, char *out, size_t *size);
esp_err_t nvs_set_str(nvs_handle_t handle, const char *key, const char *value);
esp_err_t nvs_get_blob(nvs_handle_t handle, const char *key, void *out, size_t *size);
esp_err_t nvs_set_blob(nvs_handle_t handle, const char *key, const void *value, size_t size);
esp_err_t nvs_get_i32(nvs_handle_t handle, const char *key, int32_t *out);
esp_err_t nvs_set_i32(nvs_handle_t handle, const char *key, int32_t value);
esp_err_t nvs_get_u8(nvs_handle_t handle, const char *key, uint8_t *out);
esp_err_t nvs_set_u8(nvs_handle_t handle, const char *key, uint8_t value);
esp_err_t nvs_erase_key(nvs_handle_t handle, const char *key);
esp_err_t nvs_erase_all(nvs_handle_t handle);
