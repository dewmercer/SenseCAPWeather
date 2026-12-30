// seeed_studio/shared/device_web/net/certificate.c
// Purpose:
//   Implementation of net/certificate.h, with Mbed TLS.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "net/certificate.h"

#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "esp_random.h"
#include "mbedtls/ecp.h"
#include "mbedtls/oid.h"
#include "mbedtls/pk.h"
#include "mbedtls/x509_crt.h"
#include "nvs.h"

// Log tag.
static const char *TAG = "certificate";
// NVS namespace and key of the saved certificate, a certificate_t. The name is
// the first display's that had one; see storage/web_access.c.
#define NVS_NAMESPACE "reterminal"
#define KEY_CERTIFICATE "certificate"
// How long a certificate is valid, seconds. Browsers dislike more than 398 days.
#define VALID_S (397LL * 24 * 60 * 60)
// How long before its end it's replaced, seconds.
#define RENEW_BEFORE_S (30LL * 24 * 60 * 60)
// How far back it starts, seconds, for browsers whose clocks are slow.
#define START_BEFORE_S (24LL * 60 * 60)
// Bytes in the serial number.
#define SERIAL_BYTES 16

// Mbed TLS's random number callback, from the hardware generator (Wi-Fi is on,
// so it's truly random). context: unused. out/size: filled. Returns: 0.
static int random_bytes(void *context, unsigned char *out, size_t size)
{
    (void)context;
    esp_fill_random(out, size);
    return 0;
}

// Writes a time the way certificates do, YYYYMMDDhhmmss in UTC.
// t: Unix seconds. out: receives it. Returns: nothing (void).
static void certificate_time(time_t t, char out[16])
{
    struct tm utc;
    gmtime_r(&t, &utc);
    strftime(out, 16, "%Y%m%d%H%M%S", &utc);
}

// Makes a P-256 key and a certificate for it. address, now: as in
// certificate_get(). out: receives them. Returns: 0, or Mbed TLS's error.
static int make(uint32_t address, time_t now, certificate_t *out)
{
    mbedtls_pk_context key;
    mbedtls_x509write_cert writer;
    mbedtls_pk_init(&key);
    mbedtls_x509write_crt_init(&writer);
    memset(out, 0, sizeof(*out));

    char name[32], start[16], end[16];
    uint8_t bytes[4], serial[SERIAL_BYTES];
    memcpy(bytes, &address, sizeof(bytes));
    snprintf(name, sizeof(name), "CN=%u.%u.%u.%u", bytes[0], bytes[1], bytes[2], bytes[3]);
    certificate_time(now - START_BEFORE_S, start);
    certificate_time(now + VALID_S, end);
    esp_fill_random(serial, sizeof(serial));
    serial[0] = (uint8_t)((serial[0] & 0x7F) | 0x40); // positive, with no leading zero

    // Browsers match the address against this, not against the name.
    mbedtls_x509_san_list san = {.node = {.type = MBEDTLS_X509_SAN_IP_ADDRESS}};
    san.node.san.unstructured_name.p = bytes;
    san.node.san.unstructured_name.len = sizeof(bytes);
    mbedtls_asn1_sequence usage = {.buf = {.tag = MBEDTLS_ASN1_OID, .len = MBEDTLS_OID_SIZE(MBEDTLS_OID_SERVER_AUTH),
                                           .p = (unsigned char *)MBEDTLS_OID_SERVER_AUTH}};

    mbedtls_x509write_crt_set_version(&writer, MBEDTLS_X509_CRT_VERSION_3);
    mbedtls_x509write_crt_set_md_alg(&writer, MBEDTLS_MD_SHA256);
    int err = mbedtls_pk_setup(&key, mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY));
    if (err == 0) err = mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1, mbedtls_pk_ec(key), random_bytes, NULL);
    mbedtls_x509write_crt_set_subject_key(&writer, &key);
    mbedtls_x509write_crt_set_issuer_key(&writer, &key);
    if (err == 0) err = mbedtls_x509write_crt_set_subject_name(&writer, name);
    if (err == 0) err = mbedtls_x509write_crt_set_issuer_name(&writer, name);
    if (err == 0) err = mbedtls_x509write_crt_set_serial_raw(&writer, serial, sizeof(serial));
    if (err == 0) err = mbedtls_x509write_crt_set_validity(&writer, start, end);
    if (err == 0) err = mbedtls_x509write_crt_set_basic_constraints(&writer, 0, -1);
    if (err == 0) err = mbedtls_x509write_crt_set_key_usage(&writer, MBEDTLS_X509_KU_DIGITAL_SIGNATURE);
    if (err == 0) err = mbedtls_x509write_crt_set_ext_key_usage(&writer, &usage);
    if (err == 0) err = mbedtls_x509write_crt_set_subject_alternative_name(&writer, &san);
    // Both of these write at the end of the buffer and return the length.
    if (err == 0) {
        err = mbedtls_x509write_crt_der(&writer, out->der, sizeof(out->der), random_bytes, NULL);
        if (err > 0) {
            out->length = (uint16_t)err;
            memmove(out->der, out->der + sizeof(out->der) - err, (size_t)err);
            err = mbedtls_pk_write_key_der(&key, out->key, sizeof(out->key));
        }
        if (err > 0) {
            out->key_length = (uint16_t)err;
            memmove(out->key, out->key + sizeof(out->key) - err, (size_t)err);
            err = 0;
        }
    }
    out->address = address;
    out->renew = now + VALID_S - RENEW_BEFORE_S;
    mbedtls_x509write_crt_free(&writer);
    mbedtls_pk_free(&key);
    return err;
}

// See certificate.h.
esp_err_t certificate_get(uint32_t address, time_t now, certificate_t *out)
{
    nvs_handle_t handle = 0;
    esp_err_t saved = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (saved == ESP_OK) {
        size_t size = sizeof(*out);
        // A start date in the future means the clock was wrong when it was made.
        if (nvs_get_blob(handle, KEY_CERTIFICATE, out, &size) == ESP_OK && size == sizeof(*out) &&
            out->address == address && now < out->renew && out->renew - now <= VALID_S - RENEW_BEFORE_S + START_BEFORE_S) {
            nvs_close(handle);
            return ESP_OK;
        }
    }
    int err = make(address, now, out);
    if (err != 0) {
        ESP_LOGE(TAG, "can't make a certificate: -0x%04x", (unsigned)-err);
    } else {
        ESP_LOGI(TAG, "made a certificate for the new address, %u bytes", out->length);
        if (saved == ESP_OK) saved = nvs_set_blob(handle, KEY_CERTIFICATE, out, sizeof(*out));
        if (saved == ESP_OK) saved = nvs_commit(handle);
        if (saved != ESP_OK) ESP_LOGE(TAG, "can't save the certificate: %s", esp_err_to_name(saved));
    }
    if (handle != 0) nvs_close(handle);
    return err == 0 ? ESP_OK : ESP_FAIL;
}
