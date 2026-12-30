// seeed_studio/shared/device_web/net/setup_network.c
// Purpose:
//   Implementation of net/setup_network.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "net/setup_network.h"

#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "model/captive_dns.h"

// Log tag.
static const char *TAG = "setup_network";
// Phones that can be on the network at once.
#define PHONES_MAX 4
// The DNS task's stack, bytes, and priority.
#define DNS_STACK 4096
#define DNS_PRIORITY 5

// The network's interface; NULL until it's first started.
static esp_netif_t *s_netif;

// Task that answers DNS on the network until the device restarts. arg: unused.
// Returns: nothing (void); ends only if it can't open its socket.
static void dns_task(void *arg)
{
    (void)arg;
    static uint8_t packet[CAPTIVE_DNS_MAX];
    const uint32_t address = inet_addr(SETUP_NETWORK_ADDRESS);
    // Bound to this address, so never answering on the user's own network.
    const struct sockaddr_in local = {.sin_family = AF_INET, .sin_port = htons(53), .sin_addr.s_addr = address};
    const int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (fd < 0 || bind(fd, (const struct sockaddr *)&local, sizeof(local)) != 0) {
        ESP_LOGE(TAG, "no DNS; the page still opens by its address");
        if (fd >= 0) close(fd);
        vTaskDelete(NULL);
        return;
    }
    for (;;) {
        struct sockaddr_storage from;
        socklen_t from_size = sizeof(from);
        const int length = recvfrom(fd, packet, sizeof(packet), 0, (struct sockaddr *)&from, &from_size);
        if (length <= 0) {
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }
        const size_t reply = captive_dns_reply(packet, (size_t)length, address);
        if (reply > 0) sendto(fd, packet, reply, 0, (struct sockaddr *)&from, from_size);
    }
}

// Creates the interface with its address. Takes no arguments. Returns: ESP_OK or the error.
static esp_err_t create_interface(void)
{
    esp_netif_t *netif = esp_netif_create_default_wifi_ap();
    if (netif == NULL) return ESP_ERR_NO_MEM;
    s_netif = netif;
    esp_netif_ip_info_t ip = {0};
    ip.ip.addr = ip.gw.addr = esp_ip4addr_aton(SETUP_NETWORK_ADDRESS);
    ip.netmask.addr = esp_ip4addr_aton("255.255.255.0");
    esp_netif_dhcps_stop(netif); // it starts again with the network
    ESP_RETURN_ON_ERROR(esp_netif_set_ip_info(netif, &ip), TAG, "address");
    esp_netif_dns_info_t dns = {.ip.type = ESP_IPADDR_TYPE_V4, .ip.u_addr.ip4 = ip.ip};
    ESP_RETURN_ON_ERROR(esp_netif_set_dns_info(netif, ESP_NETIF_DNS_MAIN, &dns), TAG, "DNS address");
    uint8_t offer = 1; // tell phones to use that DNS server
    return esp_netif_dhcps_option(netif, ESP_NETIF_OP_SET, ESP_NETIF_DOMAIN_NAME_SERVER, &offer, sizeof(offer));
}

// See setup_network.h.
esp_err_t setup_network_start(const char *ssid, const char *password)
{
    const bool first = s_netif == NULL;
    if (first) ESP_RETURN_ON_ERROR(create_interface(), TAG, "interface");
    wifi_config_t config = {.ap = {.authmode = WIFI_AUTH_WPA2_PSK, .max_connection = PHONES_MAX, .channel = 1}};
    strlcpy((char *)config.ap.ssid, ssid, sizeof(config.ap.ssid));
    strlcpy((char *)config.ap.password, password, sizeof(config.ap.password));
    ESP_RETURN_ON_ERROR(esp_wifi_set_storage(WIFI_STORAGE_RAM), TAG, "storage");
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_APSTA), TAG, "mode");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_AP, &config), TAG, "network");
    if (first && xTaskCreate(dns_task, "setup_dns", DNS_STACK, NULL, DNS_PRIORITY, NULL) != pdPASS) {
        ESP_LOGE(TAG, "no memory for DNS; the page still opens by its address");
    }
    ESP_LOGI(TAG, "network \"%s\" is on", ssid);
    return ESP_OK;
}

// See setup_network.h.
void setup_network_stop(void)
{
    if (s_netif == NULL) return;
    const esp_err_t err = esp_wifi_set_mode(WIFI_MODE_STA);
    ESP_LOGI(TAG, "network off: %s", esp_err_to_name(err));
}
