// seeed_studio/shared/host_tests/test_network.c
// Purpose:
//   Host tests for the weather services' clients, against scripted replies: what
//   is asked, what is made of the answers, and what happens to bad ones.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "check.h"
#include "fake_idf.h"
#include "net/air_quality_client.h"
#include "net/forecast_client.h"
#include "net/http.h"
#include "net/nws_alerts_client.h"
#include "net/sensecap_client.h"
#include "net/station.h"
#include "net/station_check.h"
#include "net/time_sync.h"
#include "storage/records_store.h"

// The station asked about; its details encode as AUTH.
static const sensecap_credentials_t CREDS = {"2CF7F1C0AABBCCDD", "ID", "KEY"};
#define AUTH "Basic SUQ6S0VZ"
// How the device introduces itself.
#define AGENT "Test/1.0"
// Where the station is, degrees.
#define LATITUDE 47.6062
#define LONGITUDE -122.3321
// Two readings, of which one has no value yet, and one is of an unknown kind.
#define READINGS "{\"code\":\"0\",\"data\":[{\"points\":[" \
    "{\"measurement_id\":\"4097\",\"measurement_value\":7.5,\"time\":\"2026-12-26T22:40:00.000Z\"}," \
    "{\"measurement_id\":\"4098\",\"measurement_value\":null,\"time\":\"2026-12-26T22:40:00.000Z\"}]}," \
    "{\"points\":[{\"measurement_id\":\"9999\",\"measurement_value\":1,\"time\":\"2026-12-26T22:41:00.000Z\"}]}]}"
// The first reading's time, Unix seconds.
#define READING_TIME 1798324800
// A device record with a position, and one without.
#define PLACED "{\"code\":\"0\",\"data\":[{\"device_name\":\"Roof\",\"position\":{\"latitude\":47.6062,\"longitude\":-122.3321}}]}"
#define UNPLACED "{\"code\":\"0\",\"data\":[{\"device_name\":\"Roof\",\"position\":null}]}"

// Whether request number i went to an address. url: all of it. Returns: true if so.
static bool asked(int i, const char *url)
{
    if (strcmp(fake_requests[i].url, url) == 0) return true;
    printf("  request %d went to %s\n", i, fake_requests[i].url);
    return false;
}

// Makes a request for http_fetch(). Takes no arguments. Returns: it.
static http_request_t plain(void)
{
    return (http_request_t){.name = "test", .url = "https://example.com/", .accept = "text/plain", .user_agent = AGENT,
                            .header_bytes = 4096};
}

// Fetching: headers, replies in pieces, and every way to fail.
static void test_http(void)
{
    char *body;
    int status;
    const http_request_t request = plain();
    char *big = malloc(100001), *huge = malloc(1100001);
    memset(big, 'x', 100000);
    memset(huge, 'x', 1100000);
    big[100000] = huge[1100000] = '\0';

    fake_http_reply(ESP_OK, 200, "hello");
    OK(http_fetch(&request, &body, &status) == ESP_OK && status == 200 && strcmp(body, "hello") == 0);
    free(body);
    OK(asked(0, "https://example.com/") && !fake_requests[0].post && fake_requests[0].buffer_size == 4096);
    OK(strcmp(fake_requests[0].accept, "text/plain") == 0 && strcmp(fake_requests[0].user_agent, AGENT) == 0);
    OK(fake_requests[0].authorization[0] == '\0');
    fake_http_reply(ESP_OK, 200, big); // outgrows the first buffer, twice
    OK(http_fetch(&request, &body, NULL) == ESP_OK && strcmp(body, big) == 0);
    free(body);
    fake_http_reply(ESP_OK, 200, huge);
    OK(http_fetch(&request, &body, &status) == ESP_ERR_INVALID_SIZE && body == NULL);
    fake_http_reply(ESP_OK, 404, "no such page");
    OK(http_fetch(&request, &body, &status) == ESP_FAIL && status == 404 && body == NULL);
    fake_http_reply(ESP_OK, 200, "");
    OK(http_fetch(&request, &body, &status) == ESP_ERR_INVALID_RESPONSE && body == NULL);
    OK(http_fetch(&request, &body, &status) == ESP_ERR_HTTP_CONNECT && status == 0 && body == NULL);
    free(big);
    free(huge);
}

// SenseCAP's latest readings, and its ways of saying no.
static void test_readings(void)
{
    sensecap_reading_t r[4];
    size_t count;
    fake_http_reply(ESP_OK, 200, READINGS);
    OK(sensecap_client_fetch_latest_readings(&CREDS, r, 4, &count) == ESP_OK && count == 2);
    OK(asked(0, "https://sensecap.seeed.cc/openapi/view_latest_telemetry_data?device_eui=2CF7F1C0AABBCCDD"));
    OK(strcmp(fake_requests[0].authorization, AUTH) == 0 && !fake_requests[0].post);
    OK(strcmp(r[0].measurement_id, "4097") == 0 && r[0].value == 7.5 && r[0].time == READING_TIME);
    OK(strcmp(r[0].label, "Temperature") != 0 || r[0].unit[0] != '\0');
    OK(strcmp(r[1].measurement_id, "9999") == 0);
    fake_http_reply(ESP_OK, 200, READINGS);
    OK(sensecap_client_fetch_latest_readings(&CREDS, r, 1, &count) == ESP_OK && count == 1);
    static const char *const BAD[] = {"{\"code\":\"11300\",\"msg\":\"refused\"}", "{\"code\":0,\"data\":[]}", "{\"data\":[]}",
                                      "<html>", "{\"code\":\"0\",\"data\":["};
    for (size_t i = 0; i < sizeof(BAD) / sizeof(BAD[0]); i++) {
        fake_http_reply(ESP_OK, 200, BAD[i]);
        OK(sensecap_client_fetch_latest_readings(&CREDS, r, 4, &count) == ESP_ERR_INVALID_RESPONSE && count == 0);
    }
    fake_http_reply(ESP_OK, 200, "{\"code\":\"0\",\"data\":[]}");
    OK(sensecap_client_fetch_latest_readings(&CREDS, r, 4, &count) == ESP_OK && count == 0);
}

// The longest details that can be saved still make a whole header.
static void test_longest_credentials(void)
{
    sensecap_credentials_t creds = CREDS;
    sensecap_reading_t r;
    size_t count;
    memset(creds.api_id, 'i', sizeof(creds.api_id) - 1);
    memset(creds.api_key, 'k', sizeof(creds.api_key) - 1);
    creds.api_id[sizeof(creds.api_id) - 1] = creds.api_key[sizeof(creds.api_key) - 1] = '\0';
    fake_http_reply(ESP_OK, 200, READINGS);
    OK(sensecap_client_fetch_latest_readings(&creds, &r, 1, &count) == ESP_OK);
    const size_t plain_bytes = sizeof(creds.api_id) + sizeof(creds.api_key) - 1; // with the colon
    OK(strlen(fake_requests[0].authorization) == 6 + (plain_bytes + 2) / 3 * 4);
}

// A history: the period asked for, and points put in order.
static void test_history(void)
{
    sensecap_history_point_t p[4];
    size_t count;
    long long start, end;
    int limit;
    static const char REPLY[] = "{\"code\":\"0\",\"data\":{\"list\":[[[1,\"4097\"]],[["
                                "[3,\"2026-12-26T22:42:00.000Z\"],[1,\"2026-12-26T22:40:00.000Z\"],[null,\"x\"],"
                                "[2,\"2026-12-26T22:41:00.000Z\"]]]]}}";
    static const char FORMAT[] = "https://sensecap.seeed.cc/openapi/list_telemetry_data?device_eui=2CF7F1C0AABBCCDD"
                                 "&measurement_id=4097&time_start=%lld&time_end=%lld&limit=%d";
    fake_http_reply(ESP_OK, 200, REPLY);
    OK(sensecap_client_fetch_history(&CREDS, "4097", p, 4, &count, 0) == ESP_OK && count == 3);
    OK(p[0].value == 1 && p[1].value == 2 && p[2].value == 3 && p[0].time == READING_TIME);
    OK(sscanf(fake_requests[0].url, FORMAT, &start, &end, &limit) == 3);
    OK(end - start == 86400000 && limit == 288 && llabs(end / 1000 - (long long)time(NULL)) < 5);
    fake_http_reply(ESP_OK, 200, REPLY);
    OK(sensecap_client_fetch_history(&CREDS, "4097", p, 2, &count, 86400) == ESP_OK && count == 2);
    OK(sscanf(fake_requests[1].url, FORMAT, &start, &end, &limit) == 3 && end - start == 172800000 && limit == 576);
    fake_http_reply(ESP_OK, 200, REPLY);
    OK(sensecap_client_fetch_history_range(&CREDS, "4097", 1000, 87400, p, 4, &count) == ESP_OK && count == 3);
    OK(asked(2, "https://sensecap.seeed.cc/openapi/list_telemetry_data?device_eui=2CF7F1C0AABBCCDD"
                "&measurement_id=4097&time_start=1000000&time_end=87400000&limit=289"));
}

// The station's position, name and health.
static void test_device(void)
{
    sensecap_device_info_t info;
    sensecap_station_status_t status;
    fake_http_reply(ESP_OK, 200, PLACED);
    OK(sensecap_client_fetch_device_info(&CREDS, &info) == ESP_OK && info.has_position);
    OK(info.latitude == LATITUDE && info.longitude == LONGITUDE && strcmp(info.name, "Roof") == 0);
    OK(asked(0, "https://sensecap.seeed.cc/openapi/view_devices") && fake_requests[0].post);
    OK(strcmp(fake_requests[0].json, "{\"device_euis\":[\"2CF7F1C0AABBCCDD\"]}") == 0);
    OK(strcmp(fake_requests[0].content_type, "application/json") == 0 && strcmp(fake_requests[0].authorization, AUTH) == 0);
    fake_http_reply(ESP_OK, 200, UNPLACED);
    OK(sensecap_client_fetch_device_info(&CREDS, &info) == ESP_OK && !info.has_position);
    fake_http_reply(ESP_OK, 200, "{\"code\":\"0\",\"data\":[]}");
    OK(sensecap_client_fetch_device_info(&CREDS, &info) != ESP_OK && !info.has_position);

    fake_http_reply(ESP_OK, 200, "{\"code\":\"0\",\"data\":[{\"online_status\":0,\"battery_status\":0,\"battery_digit\":7,"
                                 "\"report_frequency\":10}]}");
    OK(sensecap_client_fetch_station_status(&CREDS, &status) == ESP_OK);
    OK(asked(3, "https://sensecap.seeed.cc/openapi/view_device_running_status"));
    OK(!status.online && status.battery_low && status.battery_percent == 7 && status.report_interval_minutes == 10);
    fake_http_reply(ESP_OK, 200, "{\"code\":\"0\",\"data\":[{}]}"); // fields missing: no false alarm
    OK(sensecap_client_fetch_station_status(&CREDS, &status) == ESP_OK);
    OK(status.online && !status.battery_low && status.battery_percent == -1 && status.report_interval_minutes == 0);
}

// Air quality now, its history, and the UTC offset.
static void test_air_quality(void)
{
#define AIR "https://air-quality-api.open-meteo.com/v1/air-quality?latitude=47.606200&longitude=-122.332100"
    air_quality_reading_t air;
    long offset = 5;
    fake_http_reply(ESP_OK, 200, "{\"current\":{\"time\":\"2026-12-26T22:40\",\"us_aqi\":42,\"pm2_5\":9.5,\"pm10\":null}}");
    OK(air_quality_client_fetch_current(LATITUDE, LONGITUDE, &air) == ESP_OK && air.aqi == 42);
    OK(air.pm2_5 == 9.5 && air.pm10 == -1 && air.time == READING_TIME);
    OK(asked(0, AIR "&current=us_aqi,pm2_5,pm10"));
    fake_http_reply(ESP_OK, 200, "{\"current\":{\"time\":\"2026-12-26T22:40\",\"us_aqi\":null}}");
    OK(air_quality_client_fetch_current(LATITUDE, LONGITUDE, &air) == ESP_ERR_INVALID_RESPONSE);

    fake_http_reply(ESP_OK, 200, "{\"utc_offset_seconds\":-28800}");
    OK(air_quality_client_fetch_utc_offset_seconds(LATITUDE, LONGITUDE, &offset) == ESP_OK && offset == -28800);
    OK(asked(2, AIR "&current=us_aqi&timezone=auto"));
    fake_http_reply(ESP_OK, 200, "{}");
    OK(air_quality_client_fetch_utc_offset_seconds(LATITUDE, LONGITUDE, &offset) != ESP_OK && offset == -28800);

    // Only the last 24 hours of what comes back.
    char body[300], at[3][20];
    const time_t now = time(NULL), times[] = {now - 25 * 3600, now - 3600, now + 7200};
    for (int i = 0; i < 3; i++) {
        struct tm utc;
        gmtime_r(&times[i], &utc);
        strftime(at[i], sizeof(at[i]), "%Y-%m-%dT%H:%M", &utc);
    }
    snprintf(body, sizeof(body), "{\"hourly\":{\"time\":[\"%s\",\"%s\",\"%s\"],\"us_aqi\":[1,2,3]}}", at[0], at[1], at[2]);
    sensecap_history_point_t p[4];
    size_t count;
    fake_http_reply(ESP_OK, 200, body);
    OK(air_quality_client_fetch_history(LATITUDE, LONGITUDE, p, 4, &count) == ESP_OK && count == 1 && p[0].value == 2);
    OK(asked(4, AIR "&hourly=us_aqi&past_days=2&forecast_days=1&timezone=UTC"));
}

// The start of an update: three tries at the readings, with pauses between.
static void test_station_readings(void)
{
    sensecap_reading_t r[4];
    size_t count;
    fake_http_reply(ESP_ERR_HTTP_CONNECT, 0, "");
    fake_http_reply(ESP_OK, 502, "bad gateway");
    fake_http_reply(ESP_OK, 200, READINGS);
    OK(station_fetch_readings(&CREDS, 3000, r, 4, &count) == ESP_OK && count == 2);
    OK(fake_request_count == 3 && fake_now_ms == 6000);
    OK(station_fetch_readings(&CREDS, 5000, r, 4, &count) == ESP_ERR_HTTP_CONNECT);
    OK(fake_request_count == 6 && fake_now_ms == 16000); // no pause after the last
}

// Where the station is: kept as far as it's known when something fails.
static void test_station_location(void)
{
    station_location_t l = {.utc_offset_s = 3600};
    OK(!station_look_up_location(&CREDS, &l) && !l.has_position && l.utc_offset_s == 3600);
    fake_http_reply(ESP_OK, 200, PLACED);
    OK(!station_look_up_location(&CREDS, &l) && l.has_position && l.latitude == LATITUDE && l.utc_offset_s == 3600);
    fake_http_reply(ESP_OK, 200, PLACED);
    fake_http_reply(ESP_OK, 200, "{\"utc_offset_seconds\":-28800}");
    OK(station_look_up_location(&CREDS, &l) && l.longitude == LONGITUDE && l.utc_offset_s == -28800);
    fake_http_reply(ESP_OK, 200, UNPLACED);
    const int before = fake_request_count;
    OK(station_look_up_location(&CREDS, &l) && !l.has_position && l.utc_offset_s == -28800);
    OK(fake_request_count == before + 1);
}

// Details typed into the setup page are saved only once SenseCAP takes them.
static void test_station_check(void)
{
    sensecap_credentials_t saved;
    fake_http_reply(ESP_OK, 200, "{\"code\":\"11300\"}");
    OK(station_check_and_save(&CREDS) == STATION_REFUSED);
    OK(station_check_and_save(&CREDS) == STATION_UNREACHABLE && credentials_store_load(&saved) != ESP_OK);
    fake_http_reply(ESP_OK, 200, READINGS);
    OK(station_check_and_save(&CREDS) == STATION_SAVED && credentials_store_load(&saved) == ESP_OK);
    OK(strcmp(saved.api_key, "KEY") == 0);
    fake_nvs_writes_left = 0;
    const sensecap_credentials_t other = {"2CF7F1C0AABBCCDE", "ID2", "KEY2"};
    fake_http_reply(ESP_OK, 200, READINGS);
    OK(station_check_and_save(&other) == STATION_NOT_STORED);
    OK(credentials_store_load(&saved) == ESP_OK && strcmp(saved.device_eui, CREDS.device_eui) == 0);
}

// NWS alerts: who's asking, and the answer for places NWS doesn't cover.
static void test_alerts(void)
{
    nws_alerts_t alerts = {.shown = 1, .total = 1};
    fake_http_reply(ESP_OK, 400, "{}");
    OK(nws_alerts_client_fetch(AGENT, LATITUDE, LONGITUDE, READING_TIME, &alerts) && alerts.total == 0);
    OK(strncmp(fake_requests[0].url, "https://api.weather.gov/alerts/active?", 38) == 0);
    OK(strcmp(fake_requests[0].user_agent, AGENT) == 0 && strcmp(fake_requests[0].accept, "application/geo+json") == 0);
    OK(fake_requests[0].buffer_size == 4096);
    fake_http_reply(ESP_OK, 200, "{\"features\":[]}");
    OK(nws_alerts_client_fetch(AGENT, LATITUDE, LONGITUDE, READING_TIME, &alerts) && alerts.total == 0);
    alerts.total = 3;
    fake_http_reply(ESP_OK, 500, "{}");
    OK(!nws_alerts_client_fetch(AGENT, LATITUDE, LONGITUDE, READING_TIME, &alerts) && alerts.total == 3);
}

// The forecast: NWS first, else Open-Meteo, which alone is asked for a named model.
static void test_forecast(void)
{
    forecast_t forecast = {0};
    fake_http_reply(ESP_OK, 404, "{}");
    OK(!forecast_client_fetch(AGENT, LATITUDE, LONGITUDE, READING_TIME, "", &forecast) && fake_request_count == 2);
    OK(asked(0, "https://api.weather.gov/points/47.6062,-122.3321"));
    OK(strcmp(fake_requests[0].user_agent, AGENT) == 0 && strcmp(fake_requests[0].accept, "application/geo+json") == 0);
    OK(strncmp(fake_requests[1].url, "https://api.open-meteo.com/v1/forecast?", 39) == 0);
    OK(strcmp(fake_requests[1].accept, "application/json") == 0);
    OK(!forecast_client_fetch(AGENT, LATITUDE, LONGITUDE, READING_TIME, "gfs_seamless", &forecast));
    OK(fake_request_count == 3 && strstr(fake_requests[2].url, "models=gfs_seamless") != NULL);
}

// The records: one missing day a time, three requests each, kept in flash.
static void test_records(void)
{
    static const char EMPTY[] = "{\"code\":\"0\",\"data\":{\"list\":[[],[]]}}";
    OK(records_store_init() == ESP_OK);
    for (int i = 0; i < 6; i++) fake_http_reply(ESP_OK, 200, EMPTY);
    OK(records_store_backfill_one(&CREDS, 0) == ESP_OK && fake_request_count == 3);
    OK(records_store_backfill_one(&CREDS, 0) == ESP_OK && fake_request_count == 6);
    OK(strcmp(fake_requests[0].url, fake_requests[3].url) != 0); // the day before
    OK(fake_nvs_type("sensecap_rec", "days") == 'x' && fake_nvs_type("sensecap_rec", "eui") == 's');
    OK(records_store_backfill_one(&CREDS, 0) != ESP_OK && fake_request_count == 7); // tried again next time
    OK(fake_nvs_open_handles == 0 && fake_nvs_uncommitted == 0);
}

// The clock: NTP is started once, and waited for until it has answered.
static void test_time(void)
{
    fake_ntp_ms = -1;
    OK(time_sync() && fake_now_ms == 10000); // the host's clock counts as one kept through sleep
    fake_ntp_ms = 50;
    OK(time_sync() && fake_now_ms == 10050);
    OK(time_sync() && fake_now_ms == 10050 && fake_ntp_starts == 1);
    OK(fake_ntp_interval_ms == 3600000);
}

// Runs every test. Takes no arguments. Returns: 0 if all passed, else 1.
int main(void)
{
    FRESH(test_http);
    FRESH(test_readings);
    FRESH(test_longest_credentials);
    FRESH(test_history);
    FRESH(test_device);
    FRESH(test_air_quality);
    FRESH(test_station_readings);
    FRESH(test_station_location);
    FRESH(test_station_check);
    FRESH(test_alerts);
    FRESH(test_forecast);
    FRESH(test_records);
    FRESH(test_time);
    return finish("network");
}
