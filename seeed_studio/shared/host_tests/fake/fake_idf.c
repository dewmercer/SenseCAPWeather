// seeed_studio/shared/host_tests/fake/fake_idf.c
// Purpose:
//   Implementation of fake/fake_idf.h. See there for what each function does;
//   those named after ESP-IDF's take the same arguments and return the same.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "fake_idf.h"

// ---- Clock, timers and event groups.

int64_t fake_now_ms;

// A timer.
struct fake_timer {
    void (*callback)(void *arg); // called when it's due
    void *arg;                   // its argument
    int64_t due_ms;              // when, or -1 while stopped
};
// Every timer made, and how many.
static struct fake_timer s_timers[4];
static int s_timer_count;

// A Wi-Fi event on its way. Declared here as the clock delivers them.
typedef struct { esp_event_base_t base; int32_t id; int64_t due_ms; } event_t;
// The events on their way, in order, and how many.
static event_t s_events[8];
static int s_event_count;
static void deliver(event_t event);

// Runs the first thing that's due by a moment, moving the clock to it.
// until_ms: the moment. Returns: false, with the clock there, if there was nothing.
static bool step(int64_t until_ms)
{
    struct fake_timer *timer = NULL;
    for (int i = 0; i < s_timer_count; i++) {
        if (s_timers[i].due_ms >= 0 && (timer == NULL || s_timers[i].due_ms < timer->due_ms)) timer = &s_timers[i];
    }
    const int64_t event_ms = s_event_count > 0 ? s_events[0].due_ms : INT64_MAX;
    const int64_t timer_ms = timer != NULL ? timer->due_ms : INT64_MAX;
    const int64_t next_ms = event_ms <= timer_ms ? event_ms : timer_ms;
    if (next_ms > until_ms) {
        fake_now_ms = until_ms;
        return false;
    }
    if (next_ms > fake_now_ms) fake_now_ms = next_ms;
    if (event_ms <= timer_ms) {
        const event_t event = s_events[0];
        memmove(s_events, s_events + 1, (size_t)--s_event_count * sizeof(event_t));
        deliver(event);
    } else {
        timer->due_ms = -1;
        timer->callback(timer->arg);
    }
    return true;
}

void fake_run(int64_t ms)
{
    const int64_t until_ms = fake_now_ms + ms;
    while (step(until_ms)) {}
}

void vTaskDelay(TickType_t ticks) { fake_run(ticks); }
int64_t esp_timer_get_time(void) { return fake_now_ms * 1000; }

esp_err_t esp_timer_create(const esp_timer_create_args_t *args, esp_timer_handle_t *timer)
{
    assert(s_timer_count < 4);
    *timer = &s_timers[s_timer_count++];
    **timer = (struct fake_timer){args->callback, args->arg, -1};
    return ESP_OK;
}

esp_err_t esp_timer_start_once(esp_timer_handle_t timer, uint64_t us)
{
    if (timer->due_ms >= 0) return ESP_FAIL;
    timer->due_ms = fake_now_ms + (int64_t)(us / 1000);
    return ESP_OK;
}

esp_err_t esp_timer_stop(esp_timer_handle_t timer)
{
    if (timer->due_ms < 0) return ESP_FAIL;
    timer->due_ms = -1;
    return ESP_OK;
}

EventGroupHandle_t xEventGroupCreate(void) { return calloc(1, sizeof(EventBits_t)); }
EventBits_t xEventGroupSetBits(EventGroupHandle_t group, EventBits_t bits) { return *group |= bits; }
EventBits_t xEventGroupGetBits(EventGroupHandle_t group) { return *group; }

EventBits_t xEventGroupClearBits(EventGroupHandle_t group, EventBits_t bits)
{
    const EventBits_t before = *group;
    *group &= ~bits;
    return before;
}

EventBits_t xEventGroupWaitBits(EventGroupHandle_t group, EventBits_t bits, int clear, int all, TickType_t ticks)
{
    const int64_t until_ms = fake_now_ms + ticks;
    for (;;) {
        const EventBits_t set = *group;
        if (all ? (set & bits) == bits : (set & bits) != 0) {
            if (clear) *group &= ~bits;
            return set;
        }
        if (!step(until_ms)) return *group;
    }
}

SemaphoreHandle_t xSemaphoreCreateMutex(void) { return calloc(1, sizeof(int)); }

int xSemaphoreTake(SemaphoreHandle_t mutex, TickType_t ticks)
{
    (void)ticks;
    assert(*mutex == 0);
    *mutex = 1;
    return pdTRUE;
}

int xSemaphoreGive(SemaphoreHandle_t mutex)
{
    assert(*mutex == 1);
    *mutex = 0;
    return pdTRUE;
}

// ---- Wi-Fi.

const char WIFI_EVENT[] = "WIFI_EVENT", IP_EVENT[] = "IP_EVENT";
fake_network_t fake_networks[4];
int fake_wifi_attempts, fake_wifi_refuse;
bool fake_wifi_broken, fake_wifi_on;
char fake_wifi_joined[33], fake_wifi_saved[33], fake_wifi_saved_password[65];

// How long the driver takes to join, to fail to, and to disconnect, ms.
#define JOIN_MS 300
#define FAIL_MS 2000
#define DISCONNECT_MS 20
// The address every network gives: 192.168.1.20.
#define ADDRESS 0x1401A8C0u
// The network settings in RAM, and whether new ones go to flash as well.
static wifi_config_t s_config;
static wifi_storage_t s_storage = WIFI_STORAGE_FLASH;
// Whether an attempt is under way.
static bool s_joining;
// The registered event handlers, and how many.
static struct { esp_event_base_t base; int32_t id; esp_event_handler_t handler; void *arg; } s_handlers[4];
static int s_handler_count;

// Queues an event. ms: how long from now. Returns: nothing (void).
static void post(esp_event_base_t base, int32_t id, int64_t ms)
{
    assert(s_event_count < 8);
    int at = s_event_count++;
    for (; at > 0 && s_events[at - 1].due_ms > fake_now_ms + ms; at--) s_events[at] = s_events[at - 1];
    s_events[at] = (event_t){base, id, fake_now_ms + ms};
}

// Hands an event to whoever asked for it. event: which. Returns: nothing (void).
static void deliver(event_t event)
{
    wifi_event_sta_disconnected_t disconnected = {.reason = 201};
    ip_event_got_ip_t got_ip = {.ip_info.ip.addr = ADDRESS};
    const bool ip = event.base == IP_EVENT;
    if (ip) memcpy(fake_wifi_joined, s_config.sta.ssid, 32);
    if (ip || (!ip && event.id == WIFI_EVENT_STA_DISCONNECTED)) s_joining = false;
    for (int i = 0; i < s_handler_count; i++) {
        if (s_handlers[i].base != event.base || (s_handlers[i].id != ESP_EVENT_ANY_ID && s_handlers[i].id != event.id)) continue;
        s_handlers[i].handler(s_handlers[i].arg, event.base, event.id, ip ? (void *)&got_ip : (void *)&disconnected);
    }
}

// Forgets the events on their way and any connection. Returns: whether there was one, or an attempt.
static bool cut(void)
{
    const bool busy = s_joining || fake_wifi_joined[0] != '\0';
    s_joining = false;
    memset(fake_wifi_joined, 0, sizeof(fake_wifi_joined));
    s_event_count = 0;
    return busy;
}

void fake_wifi_drop(void)
{
    if (cut()) post(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, 0);
}

void fake_wifi_save(const char *ssid, const char *password)
{
    strcpy(fake_wifi_saved, ssid);
    strcpy(fake_wifi_saved_password, password);
}

esp_err_t esp_event_loop_create_default(void) { return ESP_OK; }
esp_err_t esp_netif_init(void) { return ESP_OK; }
void *esp_netif_create_default_wifi_sta(void) { return NULL; }
esp_err_t esp_wifi_set_mode(int mode) { (void)mode; return ESP_OK; }

esp_err_t esp_event_handler_register(esp_event_base_t base, int32_t id, esp_event_handler_t handler, void *arg)
{
    assert(s_handler_count < 4);
    s_handlers[s_handler_count].base = base;
    s_handlers[s_handler_count].id = id;
    s_handlers[s_handler_count].arg = arg;
    s_handlers[s_handler_count++].handler = handler;
    return ESP_OK;
}

esp_err_t esp_wifi_init(const wifi_init_config_t *config)
{
    (void)config;
    memset(&s_config, 0, sizeof(s_config));
    memcpy(s_config.sta.ssid, fake_wifi_saved, 32);
    memcpy(s_config.sta.password, fake_wifi_saved_password, 64);
    return ESP_OK;
}

esp_err_t esp_wifi_start(void)
{
    if (fake_wifi_broken) return ESP_FAIL;
    if (!fake_wifi_on) post(WIFI_EVENT, WIFI_EVENT_STA_START, 1);
    fake_wifi_on = true;
    return ESP_OK;
}

esp_err_t esp_wifi_stop(void)
{
    const bool busy = cut();
    if (busy) post(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, 1);
    fake_wifi_on = false;
    return ESP_OK;
}

esp_err_t esp_wifi_connect(void)
{
    if (!fake_wifi_on) return ESP_ERR_WIFI_NOT_STARTED;
    if (fake_wifi_refuse > 0) {
        fake_wifi_refuse--;
        return ESP_FAIL;
    }
    fake_wifi_attempts++;
    s_joining = true;
    for (int i = 0; i < 4; i++) {
        const fake_network_t *n = &fake_networks[i];
        if (n->ssid == NULL || strncmp(n->ssid, (const char *)s_config.sta.ssid, 32) != 0) continue;
        if (strncmp(n->password, (const char *)s_config.sta.password, 64) != 0) continue;
        post(WIFI_EVENT, WIFI_EVENT_STA_CONNECTED, JOIN_MS);
        post(IP_EVENT, IP_EVENT_STA_GOT_IP, JOIN_MS);
        return ESP_OK;
    }
    post(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, FAIL_MS);
    return ESP_OK;
}

esp_err_t esp_wifi_disconnect(void)
{
    if (!fake_wifi_on) return ESP_ERR_WIFI_NOT_STARTED;
    if (cut()) post(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, DISCONNECT_MS);
    return ESP_OK;
}

esp_err_t esp_wifi_set_storage(wifi_storage_t storage)
{
    s_storage = storage;
    return ESP_OK;
}

esp_err_t esp_wifi_set_config(int interface, wifi_config_t *config)
{
    (void)interface;
    // As the real driver may: settings it already has in RAM aren't written.
    const bool same = memcmp(s_config.sta.ssid, config->sta.ssid, 32) == 0 &&
                      memcmp(s_config.sta.password, config->sta.password, 64) == 0;
    s_config = *config;
    if (s_storage != WIFI_STORAGE_FLASH || same) return ESP_OK;
    memcpy(fake_wifi_saved, config->sta.ssid, 32);
    memcpy(fake_wifi_saved_password, config->sta.password, 64);
    return ESP_OK;
}

esp_err_t esp_wifi_get_config(int interface, wifi_config_t *config)
{
    (void)interface;
    *config = s_config;
    return ESP_OK;
}

esp_err_t esp_wifi_restore(void)
{
    memset(&s_config, 0, sizeof(s_config));
    fake_wifi_save("", "");
    return ESP_OK;
}

// ---- NTP.

int fake_ntp_ms = 50, fake_ntp_starts;
uint32_t fake_ntp_interval_ms;

esp_err_t esp_netif_sntp_init(const esp_sntp_config_t *config)
{
    (void)config;
    fake_ntp_starts++;
    return ESP_OK;
}

esp_err_t esp_netif_sntp_sync_wait(TickType_t ticks)
{
    const bool answers = fake_ntp_ms >= 0 && fake_ntp_ms <= (int)ticks;
    fake_run(answers ? fake_ntp_ms : (int64_t)ticks);
    return answers ? ESP_OK : ESP_FAIL;
}

void esp_sntp_set_sync_interval(uint32_t ms) { fake_ntp_interval_ms = ms; }

// ---- HTTP.

fake_request_t fake_requests[FAKE_HTTP_MAX];
int fake_request_count;
// The queued replies, how many, and how many have been used.
static struct { int error, status; const char *body; } s_replies[FAKE_HTTP_MAX];
static int s_reply_count, s_reply_used;
// Bytes of a reply passed on at a time.
#define PIECE 1000

// One client, which makes one request.
struct fake_client {
    esp_http_client_config_t config; // as given
    fake_request_t request;          // what will be sent
    int status;                      // the reply's, or -1
};

// Copies a string that may be NULL, which counts as "". out/size: receives it. Returns: nothing (void).
static void copy(char *out, size_t size, const char *text)
{
    assert(text == NULL || strlen(text) < size);
    snprintf(out, size, "%s", text != NULL ? text : "");
}

void fake_http_reply(int error, int status, const char *body)
{
    assert(s_reply_count < FAKE_HTTP_MAX);
    s_replies[s_reply_count].error = error;
    s_replies[s_reply_count].status = status;
    s_replies[s_reply_count++].body = body;
}

esp_err_t esp_crt_bundle_attach(void *conf) { (void)conf; return ESP_OK; }

esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t *config)
{
    struct fake_client *client = calloc(1, sizeof(*client));
    client->config = *config;
    client->status = -1;
    copy(client->request.url, sizeof(client->request.url), config->url);
    copy(client->request.user_agent, sizeof(client->request.user_agent), config->user_agent);
    client->request.post = config->method == HTTP_METHOD_POST;
    client->request.buffer_size = config->buffer_size;
    assert(config->crt_bundle_attach != NULL && config->timeout_ms > 0); // HTTPS is checked, and can't hang
    return client;
}

esp_err_t esp_http_client_set_method(esp_http_client_handle_t client, esp_http_client_method_t method)
{
    client->request.post = method == HTTP_METHOD_POST;
    return ESP_OK;
}

esp_err_t esp_http_client_set_header(esp_http_client_handle_t client, const char *name, const char *value)
{
    fake_request_t *r = &client->request;
    if (strcmp(name, "Accept") == 0) copy(r->accept, sizeof(r->accept), value);
    else if (strcmp(name, "Authorization") == 0) copy(r->authorization, sizeof(r->authorization), value);
    else if (strcmp(name, "Content-Type") == 0) copy(r->content_type, sizeof(r->content_type), value);
    else assert(!"unexpected header");
    return ESP_OK;
}

esp_err_t esp_http_client_set_post_field(esp_http_client_handle_t client, const char *data, int length)
{
    assert((int)strlen(data) == length);
    copy(client->request.json, sizeof(client->request.json), data);
    return ESP_OK;
}

esp_err_t esp_http_client_perform(esp_http_client_handle_t client)
{
    assert(fake_request_count < FAKE_HTTP_MAX);
    fake_requests[fake_request_count++] = client->request;
    if (s_reply_used == s_reply_count) return ESP_ERR_HTTP_CONNECT;
    const int at = s_reply_used++;
    if (s_replies[at].error != ESP_OK) return s_replies[at].error;
    client->status = s_replies[at].status;
    const char *body = s_replies[at].body;
    for (size_t left = strlen(body), n; left > 0; left -= n, body += n) {
        n = left < PIECE ? left : PIECE;
        char *piece = malloc(n); // no NUL, so that reading past it is caught
        memcpy(piece, body, n);
        client->config.event_handler(&(esp_http_client_event_t){.event_id = HTTP_EVENT_ON_DATA, .user_data = client->config.user_data,
                                                                .data = piece, .data_len = (int)n});
        free(piece);
    }
    return ESP_OK;
}

int esp_http_client_get_status_code(esp_http_client_handle_t client) { return client->status; }

esp_err_t esp_http_client_cleanup(esp_http_client_handle_t client)
{
    free(client);
    return ESP_OK;
}

int mbedtls_base64_encode(unsigned char *out, size_t size, size_t *length, const unsigned char *in, size_t in_length)
{
    static const char DIGITS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    *length = (in_length + 2) / 3 * 4;
    if (size < *length + 1) return -0x2A;
    for (size_t i = 0; i < in_length; i += 3) {
        const unsigned a = in[i], b = i + 1 < in_length ? in[i + 1] : 0, c = i + 2 < in_length ? in[i + 2] : 0;
        *out++ = (unsigned char)DIGITS[a >> 2];
        *out++ = (unsigned char)DIGITS[(a & 3) << 4 | b >> 4];
        *out++ = i + 1 < in_length ? (unsigned char)DIGITS[(b & 15) << 2 | c >> 6] : '=';
        *out++ = i + 2 < in_length ? (unsigned char)DIGITS[c & 63] : '=';
    }
    *out = '\0';
    return 0;
}

// ---- Flash storage.

int fake_nvs_init_error, fake_nvs_erased, fake_nvs_writes_left = -1, fake_nvs_open_handles, fake_nvs_uncommitted;

// Most values, and most handles open at once.
#define VALUES 64
#define HANDLES 4
// The saved values; type 0 for an unused place, otherwise as for fake_nvs_type().
static struct { char space[16], key[16], type; size_t size; uint8_t data[4096]; } s_values[VALUES];
// The open handles; space "" for an unused one. A handle is its place plus 1.
static struct { char space[16]; bool writable; int unsaved; } s_handles[HANDLES];

// Finds a value. space, key: where. Returns: its place, or -1.
static int find(const char *space, const char *key)
{
    for (int i = 0; i < VALUES; i++) {
        if (s_values[i].type != 0 && strcmp(s_values[i].space, space) == 0 && strcmp(s_values[i].key, key) == 0) return i;
    }
    return -1;
}

char fake_nvs_type(const char *space, const char *key)
{
    const int at = find(space, key);
    return at < 0 ? 0 : s_values[at].type;
}

// Reads a value. type: the type it must have. out: receives it, or NULL.
// size: room; receives its size. Returns: as nvs_get_blob().
static esp_err_t get(nvs_handle_t handle, const char *key, char type, void *out, size_t *size)
{
    const int at = find(s_handles[handle - 1].space, key);
    if (at < 0 || s_values[at].type != type) return ESP_ERR_NVS_NOT_FOUND;
    const size_t room = *size;
    *size = s_values[at].size;
    if (out == NULL) return ESP_OK;
    if (room < s_values[at].size) return ESP_ERR_NVS_INVALID_LENGTH;
    memcpy(out, s_values[at].data, s_values[at].size);
    return ESP_OK;
}

// Counts a change against the handle and the limit. Returns: ESP_OK or why it isn't allowed.
static esp_err_t change(nvs_handle_t handle)
{
    if (!s_handles[handle - 1].writable) return ESP_ERR_NVS_READ_ONLY;
    if (fake_nvs_writes_left == 0) return ESP_ERR_NVS_NOT_ENOUGH_SPACE;
    if (fake_nvs_writes_left > 0) fake_nvs_writes_left--;
    s_handles[handle - 1].unsaved++;
    return ESP_OK;
}

// Saves a value. type, value, size: what. Returns: ESP_OK or why it couldn't.
static esp_err_t set(nvs_handle_t handle, const char *key, char type, const void *value, size_t size)
{
    assert(strlen(key) < 16 && size <= sizeof(s_values[0].data));
    const esp_err_t err = change(handle);
    if (err != ESP_OK) return err;
    int at = find(s_handles[handle - 1].space, key);
    for (int i = 0; at < 0; i++) {
        assert(i < VALUES);
        if (s_values[i].type == 0) at = i;
    }
    strcpy(s_values[at].space, s_handles[handle - 1].space);
    strcpy(s_values[at].key, key);
    s_values[at].type = type;
    s_values[at].size = size;
    memcpy(s_values[at].data, value, size);
    return ESP_OK;
}

esp_err_t nvs_flash_init(void) { return fake_nvs_init_error; }

esp_err_t nvs_flash_erase(void)
{
    memset(s_values, 0, sizeof(s_values));
    fake_nvs_erased++;
    fake_nvs_init_error = 0;
    return ESP_OK;
}

esp_err_t nvs_open(const char *space, nvs_open_mode_t mode, nvs_handle_t *handle)
{
    assert(strlen(space) < 16);
    bool exists = mode == NVS_READWRITE;
    for (int i = 0; i < VALUES && !exists; i++) exists = s_values[i].type != 0 && strcmp(s_values[i].space, space) == 0;
    if (!exists) return ESP_ERR_NVS_NOT_FOUND;
    for (int i = 0; i < HANDLES; i++) {
        if (s_handles[i].space[0] != '\0') continue;
        strcpy(s_handles[i].space, space);
        s_handles[i].writable = mode == NVS_READWRITE;
        s_handles[i].unsaved = 0;
        *handle = i + 1;
        fake_nvs_open_handles++;
        return ESP_OK;
    }
    abort();
}

void nvs_close(nvs_handle_t handle)
{
    fake_nvs_uncommitted += s_handles[handle - 1].unsaved;
    s_handles[handle - 1].space[0] = '\0';
    fake_nvs_open_handles--;
}

esp_err_t nvs_commit(nvs_handle_t handle)
{
    s_handles[handle - 1].unsaved = 0;
    return ESP_OK;
}

esp_err_t nvs_get_str(nvs_handle_t h, const char *key, char *out, size_t *size) { return get(h, key, 's', out, size); }
esp_err_t nvs_get_blob(nvs_handle_t h, const char *key, void *out, size_t *size) { return get(h, key, 'x', out, size); }
esp_err_t nvs_get_i32(nvs_handle_t h, const char *key, int32_t *out) { return get(h, key, 'i', out, &(size_t){4}); }
esp_err_t nvs_get_u8(nvs_handle_t h, const char *key, uint8_t *out) { return get(h, key, 'b', out, &(size_t){1}); }
esp_err_t nvs_set_str(nvs_handle_t h, const char *key, const char *value) { return set(h, key, 's', value, strlen(value) + 1); }
esp_err_t nvs_set_blob(nvs_handle_t h, const char *key, const void *v, size_t size) { return set(h, key, 'x', v, size); }
esp_err_t nvs_set_i32(nvs_handle_t h, const char *key, int32_t value) { return set(h, key, 'i', &value, 4); }
esp_err_t nvs_set_u8(nvs_handle_t h, const char *key, uint8_t value) { return set(h, key, 'b', &value, 1); }

esp_err_t nvs_erase_key(nvs_handle_t handle, const char *key)
{
    const int at = find(s_handles[handle - 1].space, key);
    if (at < 0) return ESP_ERR_NVS_NOT_FOUND;
    const esp_err_t err = change(handle);
    if (err == ESP_OK) s_values[at].type = 0;
    return err;
}

esp_err_t nvs_erase_all(nvs_handle_t handle)
{
    const esp_err_t err = change(handle);
    for (int i = 0; i < VALUES && err == ESP_OK; i++) {
        if (strcmp(s_values[i].space, s_handles[handle - 1].space) == 0) s_values[i].type = 0;
    }
    return err;
}

// ---- Odds and ends.

const char *esp_err_to_name(esp_err_t err)
{
    static char text[16];
    snprintf(text, sizeof(text), "0x%x", (unsigned)err);
    return text;
}

uint32_t esp_random(void) { return (uint32_t)rand(); }

size_t fake_strlcpy(char *to, const char *from, size_t size)
{
    if (size > 0) snprintf(to, size, "%s", from);
    return strlen(from);
}
