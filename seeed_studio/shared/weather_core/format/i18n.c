// seeed_studio/shared/weather_core/format/i18n.c
// Purpose:
//   Implementation of format/i18n.h: current language, language tags, table lookup and date
//   formats.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "format/i18n.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef I18N_CHINESE
#include <strings.h>
#endif

// The language in use. Written by i18n_set_language() (at boot, and from
// the provisioning task when pairing delivers a language) and read by the
// UI task; a single aligned int, so a racing reader sees the old or the
// new value, never a torn one. Valid range: I18N_EN .. I18N_LANG_COUNT - 1.
static volatile int s_language = I18N_EN;

// Canonical tag per language, in i18n_lang_t order.
static const char *const LANG_TAGS[I18N_LANG_COUNT] = {"en", "fr", "de", "es", "it", "nl", "pt-BR", "pt-PT",
#ifdef I18N_CHINESE
                                                        "zh-Hans",
#endif
};

// Abbreviated month names per language, January first. The Portuguese
// varieties share theirs.
static const char *const MONTHS[I18N_LANG_COUNT][12] = {
    {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"},
    {"janv.", "f\303\251vr.", "mars", "avr.", "mai", "juin", "juil.", "ao\303\273t", "sept.", "oct.", "nov.",
     "d\303\251c."},
    {"Jan.", "Feb.", "M\303\244rz", "Apr.", "Mai", "Juni", "Juli", "Aug.", "Sept.", "Okt.", "Nov.", "Dez."},
    {"ene", "feb", "mar", "abr", "may", "jun", "jul", "ago", "sept", "oct", "nov", "dic"},
    {"gen", "feb", "mar", "apr", "mag", "giu", "lug", "ago", "set", "ott", "nov", "dic"},
    {"jan", "feb", "mrt", "apr", "mei", "jun", "jul", "aug", "sep", "okt", "nov", "dec"},
    {"jan.", "fev.", "mar.", "abr.", "mai.", "jun.", "jul.", "ago.", "set.", "out.", "nov.", "dez."},
    {"jan.", "fev.", "mar.", "abr.", "mai.", "jun.", "jul.", "ago.", "set.", "out.", "nov.", "dez."},
#ifdef I18N_CHINESE
    {"1\346\234\210", "2\346\234\210", "3\346\234\210", "4\346\234\210", "5\346\234\210", "6\346\234\210", "7\346\234\210", "8\346\234\210", "9\346\234\210", "10\346\234\210", "11\346\234\210", "12\346\234\210"},
#endif
};

// Abbreviated weekday names per language, Sunday first.
static const char *const WEEKDAYS[I18N_LANG_COUNT][7] = {
    {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"},
    {"dim.", "lun.", "mar.", "mer.", "jeu.", "ven.", "sam."},
    {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"},
    {"dom", "lun", "mar", "mi\303\251", "jue", "vie", "s\303\241b"},
    {"dom", "lun", "mar", "mer", "gio", "ven", "sab"},
    {"zo", "ma", "di", "wo", "do", "vr", "za"},
    {"dom.", "seg.", "ter.", "qua.", "qui.", "sex.", "s\303\241b."},
    {"dom.", "seg.", "ter.", "qua.", "qui.", "sex.", "s\303\241b."},
#ifdef I18N_CHINESE
    {"\345\221\250\346\227\245", "\345\221\250\344\270\200", "\345\221\250\344\272\214", "\345\221\250\344\270\211", "\345\221\250\345\233\233", "\345\221\250\344\272\224", "\345\221\250\345\205\255"},
#endif
};

// See i18n.h.
void i18n_set_language(i18n_lang_t lang)
{
    s_language = ((int)lang >= 0 && lang < I18N_LANG_COUNT) ? (int)lang : I18N_EN;
}

// See i18n.h.
i18n_lang_t i18n_language(void)
{
    return (i18n_lang_t)s_language;
}

// See i18n.h.
i18n_lang_t i18n_lang_from_tag(const char *tag)
{
    if (tag == NULL || strlen(tag) < 2) {
        return I18N_EN;
    }
    char primary[3] = {(char)(tag[0] | 0x20), (char)(tag[1] | 0x20), '\0'}; // ASCII lower-case
    if (tag[2] != '\0' && tag[2] != '-' && tag[2] != '_') {
        return I18N_EN; // a three-letter or malformed primary subtag
    }
    if (strcmp(primary, "pt") == 0) {
        // "pt-BR"/"pt_br": the region subtag is exactly "br", any case.
        bool brazil = tag[2] != '\0' && (tag[3] | 0x20) == 'b' && (tag[4] | 0x20) == 'r' &&
                      (tag[5] == '\0' || tag[5] == '-' || tag[5] == '_');
        return brazil ? I18N_PT_BR : I18N_PT_PT;
    }
#ifdef I18N_CHINESE
    if (strcmp(primary, "zh") == 0) {
        // Traditional Chinese is written differently, so it isn't offered this.
        static const char *const TRADITIONAL[] = {"hant", "tw", "hk", "mo"};
        for (const char *subtag = tag + 2; *subtag != '\0'; subtag += strcspn(subtag, "-_")) {
            subtag++;
            for (size_t i = 0; i < sizeof(TRADITIONAL) / sizeof(TRADITIONAL[0]); i++) {
                const size_t length = strlen(TRADITIONAL[i]);
                if (strcspn(subtag, "-_") == length && strncasecmp(subtag, TRADITIONAL[i], length) == 0) return I18N_EN;
            }
        }
        return I18N_ZH;
    }
#endif
    for (int lang = I18N_FR; lang < I18N_PT_BR; lang++) {
        if (strcmp(primary, LANG_TAGS[lang]) == 0) {
            return (i18n_lang_t)lang;
        }
    }
    return I18N_EN;
}

// See i18n.h.
const char *i18n_lang_tag(i18n_lang_t lang)
{
    return ((int)lang >= 0 && lang < I18N_LANG_COUNT) ? LANG_TAGS[lang] : LANG_TAGS[I18N_EN];
}

// bsearch() comparator: `key` is the English string, `element` an entry of
// either table, whose first member is its English text.
// Returns: <0, 0 or >0 as strcmp() orders the two English strings.
static int compare_entry(const void *key, const void *element)
{
    return strcmp((const char *)key, *(const char *const *)element);
}

// See i18n.h.
const char *tr(const char *english)
{
    int lang = s_language;
    if (lang == I18N_EN) {
        return english;
    }
#ifdef I18N_CHINESE
    if (lang == I18N_ZH) {
        const i18n_chinese_t *found = bsearch(english, I18N_CHINESE_STRINGS, I18N_CHINESE_COUNT,
                                              sizeof(I18N_CHINESE_STRINGS[0]), compare_entry);
        return found != NULL ? found->chinese : english;
    }
#endif
    const i18n_entry_t *entry =
        bsearch(english, I18N_STRINGS, I18N_STRING_COUNT, sizeof(I18N_STRINGS[0]), compare_entry);
    return entry != NULL ? entry->text[lang - 1] : english;
}

// See i18n.h.
void i18n_format_month_day(int month0, int day, int year, char *out, size_t out_size)
{
    if (out_size == 0) {
        return;
    }
    int lang = s_language;
    const char *month = MONTHS[lang][(month0 % 12 + 12) % 12];
    switch (lang) {
    case I18N_EN:
        if (year >= 0) snprintf(out, out_size, "%s %d, %d", month, day, year);
        else snprintf(out, out_size, "%s %d", month, day);
        break;
    case I18N_DE:
        if (year >= 0) snprintf(out, out_size, "%d. %s %d", day, month, year);
        else snprintf(out, out_size, "%d. %s", day, month);
        break;
    case I18N_PT_BR:
    case I18N_PT_PT:
        if (year >= 0) snprintf(out, out_size, "%d de %s de %d", day, month, year);
        else snprintf(out, out_size, "%d de %s", day, month);
        break;
#ifdef I18N_CHINESE
    case I18N_ZH:
        if (year >= 0) snprintf(out, out_size, "%d\345\271\264%s%d\346\227\245", year, month, day);
        else snprintf(out, out_size, "%s%d\346\227\245", month, day);
        break;
#endif
    default: // French, Spanish, Italian, Dutch: "31 oct. 2024"
        if (year >= 0) snprintf(out, out_size, "%d %s %d", day, month, year);
        else snprintf(out, out_size, "%d %s", day, month);
        break;
    }
}

// See i18n.h.
const char *i18n_numeric_date_format(bool with_year)
{
    switch (s_language) {
    case I18N_EN: return with_year ? "%m/%d/%y" : "%m/%d";
    case I18N_DE: return with_year ? "%d.%m.%y" : "%d.%m.";
    case I18N_NL: return with_year ? "%d-%m-%y" : "%d-%m";
#ifdef I18N_CHINESE
    case I18N_ZH: return with_year ? "%y/%m/%d" : "%m/%d";
#endif
    default: return with_year ? "%d/%m/%y" : "%d/%m";
    }
}

// See i18n.h.
const char *i18n_weekday(int weekday)
{
    return WEEKDAYS[s_language][(weekday % 7 + 7) % 7];
}
