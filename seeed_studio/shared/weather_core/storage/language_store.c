// seeed_studio/shared/weather_core/storage/language_store.c
// Purpose:
//   NVS persistence of the UI language; see storage/language_store.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "language_store.h"

#include "storage/nvs_util.h"

// Own NVS namespace, separate from every other store's (same physical
// "nvs" partition — see ../../partitions.csv). Fixed string.
static const char *NVS_NAMESPACE = "sensecap_lang";

// NVS key under NVS_NAMESPACE holding the language tag string (at most
// "zh-Hans" plus NUL). Fixed string.
static const char *KEY_LANGUAGE = "language";

// See language_store.h for this function's full argument/return-value
// contract.
esp_err_t language_store_load(i18n_lang_t *out)
{
    char tag[8]; // "zh-Hans" (the e-paper displays only) is the longest tag, 7 chars + NUL
    *out = nvs_util_load_text(NVS_NAMESPACE, KEY_LANGUAGE, tag, sizeof(tag)) ? i18n_lang_from_tag(tag) : I18N_EN;
    return ESP_OK;
}

// See language_store.h for this function's full argument/return-value
// contract.
esp_err_t language_store_save(i18n_lang_t lang)
{
    return nvs_util_save_text(NVS_NAMESPACE, KEY_LANGUAGE, i18n_lang_tag(lang));
}
