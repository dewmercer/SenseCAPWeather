// seeed_studio/shared/weather_core/storage/language_store.c
// Purpose:
//   NVS persistence of the UI language; see storage/language_store.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "storage/language_store.h"

#include "storage/nvs_util.h"

// Own NVS namespace, separate from every other store's (same physical
// "nvs" partition). Fixed string.
static const char *NVS_NAMESPACE = "sensecap_lang";

// NVS key under NVS_NAMESPACE holding the language tag string (at most
// "zh-Hans" plus NUL). Fixed string.
static const char *KEY_LANGUAGE = "language";

// See language_store.h for this function's full argument/return-value
// contract.
esp_err_t language_store_load(i18n_lang_t *out)
{
    char tag[8]; // "zh-Hans" is the longest tag, 7 chars + NUL
    nvs_util_get_str(NVS_NAMESPACE, KEY_LANGUAGE, tag, sizeof(tag));
    *out = i18n_lang_from_tag(tag); // "" if nothing is saved, which gives English
    return ESP_OK;
}

// See language_store.h for this function's full argument/return-value
// contract.
esp_err_t language_store_save(i18n_lang_t lang)
{
    return nvs_util_set_str(NVS_NAMESPACE, KEY_LANGUAGE, i18n_lang_tag(lang));
}
