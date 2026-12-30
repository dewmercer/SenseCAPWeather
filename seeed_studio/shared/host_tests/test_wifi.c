// seeed_studio/shared/host_tests/test_wifi.c
// Purpose:
//   Host tests for net/wifi.c, against a simulated driver and clock: joining,
//   losing and changing networks, and what is left saved in flash.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include <string.h>

#include "check.h"
#include "fake_idf.h"
#include "net/wifi.h"

// The network the device is set up for, another in range, and an open one.
#define HOME "Home", "home password"
#define OTHER "Other", "other password"
#define GUEST "Guest", ""
// Longest wait passed to the functions, ms.
#define WAIT_MS 20000

// Puts the networks in range. Takes no arguments. Returns: nothing (void).
static void networks(void)
{
    fake_networks[0] = (fake_network_t){HOME};
    fake_networks[1] = (fake_network_t){OTHER};
    fake_networks[2] = (fake_network_t){GUEST};
}

// Starts as a device that's always on (the Indicator), set up for HOME.
static void always_on(void)
{
    networks();
    fake_wifi_save(HOME);
    wifi_set_options(&(wifi_options_t){.back_off = true, .leave_ms = 1000});
}

// Starts as a device on battery, set up for HOME.
static void on_battery(void)
{
    networks();
    fake_wifi_save(HOME);
}

// Whether flash holds a network. ssid, password: which. Returns: true if so.
static bool saved(const char *ssid, const char *password)
{
    return strcmp(fake_wifi_saved, ssid) == 0 && strcmp(fake_wifi_saved_password, password) == 0;
}

// Joins the saved network, has an address, and gives it up when stopped.
static void test_connect(void)
{
    char text[16], ssid[33];
    on_battery();
    OK(wifi_address() == 0);
    OK(wifi_connect(WAIT_MS));
    wifi_address_text(wifi_address(), text);
    wifi_ssid(ssid);
    OK(strcmp(text, "192.168.1.20") == 0 && strcmp(ssid, "Home") == 0);
    OK(fake_now_ms < 1000 && fake_wifi_attempts == 1);
    OK(wifi_connect(WAIT_MS) && fake_wifi_attempts == 1); // already connected
    wifi_stop();
    fake_run(5000);
    wifi_address_text(wifi_address(), text);
    OK(!fake_wifi_on && wifi_address() == 0 && text[0] == '\0' && fake_wifi_attempts == 1);
    OK(wifi_connect(WAIT_MS) && fake_wifi_attempts == 2); // on again
}

// On battery: every try follows at once, for as long as the caller waits.
static void test_battery_retries(void)
{
    on_battery();
    fake_networks[0].ssid = NULL;
    OK(!wifi_connect(WAIT_MS));
    OK(fake_now_ms == WAIT_MS);
    OK(fake_wifi_attempts == 10); // 2 s each, which leaves no pauses
    OK(!wifi_connect(3 * WAIT_MS)); // and still, past ten failures
    OK(fake_now_ms == 4 * WAIT_MS && fake_wifi_attempts == 40);
    networks();
    OK(wifi_connect(WAIT_MS));
}

// Always on: ten quick tries, then ever longer pauses, but never giving up.
static void test_back_off(void)
{
    always_on();
    fake_networks[0].ssid = NULL;
    OK(wifi_start() == ESP_OK);
    OK(!wifi_wait(60000));
    OK(fake_now_ms < 30000 && fake_wifi_attempts == 11); // the wait ends once the quick tries have failed
    const int before = fake_wifi_attempts;
    fake_run(60 * 60 * 1000);
    OK(fake_wifi_attempts > before + 50 && fake_wifi_attempts < before + 70); // about one a minute
    networks();
    fake_run(70000);
    OK(wifi_address() != 0);
    fake_wifi_drop(); // lost again: starts over with quick tries
    fake_run(1000);
    OK(wifi_address() != 0);
}

// A lost connection comes back by itself; one given up doesn't.
static void test_drop(void)
{
    on_battery();
    OK(wifi_connect(WAIT_MS));
    fake_wifi_drop();
    fake_run(1);
    OK(wifi_address() == 0);
    fake_run(1000);
    OK(wifi_address() != 0);
    const int64_t start = fake_now_ms;
    wifi_leave();
    OK(fake_now_ms - start < 100 && wifi_address() == 0);
    fake_run(60000);
    OK(wifi_address() == 0 && fake_wifi_joined[0] == '\0');
    wifi_keep();
    fake_run(1000);
    OK(wifi_address() != 0);
}

// The driver refusing to start an attempt sends no event, so a timer has to try again.
static void test_refused(void)
{
    always_on();
    fake_wifi_refuse = 1;
    OK(wifi_start() == ESP_OK && !wifi_wait(4000));
    OK(wifi_wait(4000));
}

// A driver that won't start is reported rather than waited for.
static void test_broken(void)
{
    on_battery();
    fake_wifi_broken = true;
    OK(!wifi_connect(WAIT_MS) && fake_now_ms == 0);
}

// Leaving before the driver has started has nothing to wait for.
static void test_leave_unstarted(void)
{
    always_on();
    wifi_init();
    wifi_leave();
    OK(fake_now_ms == 0);
}

// The e-paper setup page: a network is tried, and only then saved.
static void test_try(void)
{
    networks();
    wifi_init();
    OK(wifi_start() == ESP_OK);
    wifi_stop();
    OK(esp_wifi_start() == ESP_OK); // as setup_network.c's access point does
    fake_run(100);
    OK(!wifi_try("Home", "wrong password", WAIT_MS));
    OK(saved("", ""));
    const int attempts = fake_wifi_attempts;
    fake_run(60000);
    OK(fake_wifi_attempts == attempts); // it has stopped trying
    OK(wifi_try(HOME, WAIT_MS));
    OK(wifi_address() != 0 && saved("", ""));
    OK(wifi_save(HOME));
    OK(saved(HOME)); // though the driver already had it in RAM
    OK(wifi_address() == 0);
    OK(wifi_try(GUEST, WAIT_MS) && saved(HOME));
}

// The Indicator's typed-in network: saved if it works, else nothing is.
static void test_try_and_save(void)
{
    always_on();
    wifi_init();
    OK(wifi_try_and_save(OTHER, WAIT_MS));
    OK(saved(OTHER) && fake_wifi_joined[0] == '\0');
    OK(!wifi_try_and_save("Home", "wrong password", WAIT_MS));
    OK(saved("", ""));
    OK(!wifi_try_and_save("Nowhere", "wrong password", WAIT_MS));
    OK(wifi_try_and_save(GUEST, WAIT_MS) && saved(GUEST));
}

// The web page's change of network: goes back if the new one can't be joined.
static void test_switch(void)
{
    on_battery();
    OK(wifi_connect(WAIT_MS));
    OK(wifi_switch(OTHER, WAIT_MS));
    OK(saved(OTHER) && strcmp(fake_wifi_joined, "Other") == 0);
    OK(!wifi_switch("Home", "wrong password", WAIT_MS));
    OK(saved(OTHER) && strcmp(fake_wifi_joined, "Other") == 0 && wifi_address() != 0);
}

// Names and passwords of the greatest length have no NUL in the driver's settings.
static void test_longest(void)
{
    static const char SSID[] = "12345678901234567890123456789012";
    static const char KEY[] = "1234567890123456789012345678901234567890123456789012345678901234";
    char ssid[33];
    networks();
    fake_networks[3] = (fake_network_t){SSID, KEY};
    wifi_init();
    OK(esp_wifi_start() == ESP_OK && wifi_try(SSID, KEY, WAIT_MS) && wifi_save(SSID, KEY));
    wifi_ssid(ssid);
    OK(strcmp(ssid, SSID) == 0 && saved(SSID, KEY));
}

// Set Up Again: the network is gone, and isn't rejoined.
static void test_forget(void)
{
    always_on();
    OK(wifi_connect(WAIT_MS));
    OK(wifi_forget() == ESP_OK && saved("", ""));
    const int attempts = fake_wifi_attempts;
    fake_wifi_drop();
    fake_run(60000);
    OK(fake_wifi_attempts == attempts);
}

// Runs every test. Takes no arguments. Returns: 0 if all passed, else 1.
int main(void)
{
    FRESH(test_connect);
    FRESH(test_battery_retries);
    FRESH(test_back_off);
    FRESH(test_drop);
    FRESH(test_refused);
    FRESH(test_broken);
    FRESH(test_leave_unstarted);
    FRESH(test_try);
    FRESH(test_try_and_save);
    FRESH(test_switch);
    FRESH(test_longest);
    FRESH(test_forget);
    return finish("wifi");
}
