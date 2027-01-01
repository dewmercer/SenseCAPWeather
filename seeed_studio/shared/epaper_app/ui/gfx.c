// seeed_studio/shared/epaper_app/ui/gfx.c
// Purpose:
//   Implementation of ui/gfx.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "ui/gfx.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

// Longest text handled by the wrapping and shortening functions, bytes.
#define TEXT_MAX 192
// Shown where text was cut (U+2026).
#define ELLIPSIS "\xE2\x80\xA6"

// The picture being drawn; set by gfx_set_target().
static uint8_t *s_buffer;
// Its size, pixels; set at the same time.
static int s_width = GFX_WIDTH, s_height = GFX_HEIGHT;

// See gfx.h.
void gfx_set_target(uint8_t *buffer, int width, int height)
{
    s_buffer = buffer;
    s_width = width;
    s_height = height;
}

// See gfx.h.
int gfx_width(void)
{
    return s_width;
}

// See gfx.h.
int gfx_height(void)
{
    return s_height;
}

// See gfx.h.
size_t gfx_bytes(void)
{
    return (size_t)(s_width * s_height / 2);
}

// See gfx.h.
void gfx_clear(ink_t ink)
{
    memset(s_buffer, (int)ink << 4 | (int)ink, gfx_bytes());
}

// Writes a 32-bit number, lowest byte first. out: 4 bytes. value: the number. Returns: nothing (void).
static void little_endian(uint8_t *out, uint32_t value)
{
    for (int i = 0; i < 4; i++) out[i] = (uint8_t)(value >> 8 * i);
}

// See gfx.h.
bool gfx_ink_black(ink_t ink)
{
    return ink != INK_WHITE && ink != INK_YELLOW;
}

// See gfx.h.
ink_t gfx_ink_shown(ink_t ink, int inks)
{
    if (inks == 2) return gfx_ink_black(ink) ? INK_BLACK : INK_WHITE;
    return inks == 4 && (ink == INK_BLUE || ink == INK_GREEN) ? INK_BLACK : ink;
}

// See gfx.h. The panel's numbers for its inks are those of ink_t.
void gfx_portrait_row(const uint8_t *picture, int width, int height, int row, uint8_t *out)
{
    memset(out, 0, (size_t)height / 4);
    for (int i = 0; i < height; i++) {
        const uint8_t byte = picture[((height - 1 - i) * width + row) / 2];
        const ink_t ink = gfx_ink_shown((ink_t)((row & 1) ? byte & 0x0F : byte >> 4), 4);
        out[i / 4] |= (uint8_t)(ink << (6 - 2 * (i % 4)));
    }
}

// See gfx.h.
void gfx_row_bits(const uint8_t *picture, int y, uint8_t out[GFX_WIDTH / 8])
{
    const uint8_t *row = picture + y * GFX_WIDTH / 2;
    memset(out, 0, GFX_WIDTH / 8);
    for (int x = 0; x < GFX_WIDTH; x++) {
        const ink_t ink = (ink_t)((x & 1) ? row[x / 2] & 0x0F : row[x / 2] >> 4);
        if (gfx_ink_black(ink)) out[x / 8] |= (uint8_t)(0x80 >> (x % 8));
    }
}

// See gfx.h.
void gfx_bmp_header(uint8_t out[GFX_BMP_HEADER], int inks)
{
    // Blue, green, red for each ink, indexed by ink_t.
    static const uint8_t COLOURS[][3] = {
        [INK_BLACK] = {0, 0, 0},     [INK_WHITE] = {240, 245, 245}, [INK_YELLOW] = {40, 200, 230},
        [INK_RED] = {58, 50, 196},   [INK_BLUE] = {180, 85, 40},    [INK_GREEN] = {75, 140, 60},
    };
    memset(out, 0, GFX_BMP_HEADER);
    out[0] = 'B';
    out[1] = 'M';
    little_endian(out + 2, GFX_BMP_HEADER + (uint32_t)gfx_bytes()); // file size
    little_endian(out + 10, GFX_BMP_HEADER);  // where the pixels start
    little_endian(out + 14, 40);              // size of the rest of the header
    little_endian(out + 18, (uint32_t)s_width);
    little_endian(out + 22, (uint32_t)-s_height); // negative: top row first
    out[26] = 1;                              // planes
    out[28] = 4;                              // bits per pixel
    little_endian(out + 34, (uint32_t)gfx_bytes());
    for (size_t i = 0; i < sizeof(COLOURS) / sizeof(COLOURS[0]); i++) {
        memcpy(out + 54 + 4 * i, COLOURS[gfx_ink_shown((ink_t)i, inks)], 3);
    }
}

// See gfx.h.
void gfx_pixel(int x, int y, ink_t ink)
{
    if (x < 0 || x >= s_width || y < 0 || y >= s_height) return;
    uint8_t *byte = &s_buffer[(y * s_width + x) / 2];
    *byte = (x & 1) ? (uint8_t)((*byte & 0xF0) | ink) : (uint8_t)((*byte & 0x0F) | ink << 4);
}

// See gfx.h.
ink_t gfx_get(int x, int y)
{
    uint8_t byte = s_buffer[(y * s_width + x) / 2];
    return (ink_t)((x & 1) ? byte & 0x0F : byte >> 4);
}

// See gfx.h.
void gfx_rect(int x, int y, int w, int h, ink_t ink)
{
    for (int j = y; j < y + h; j++) {
        for (int i = x; i < x + w; i++) gfx_pixel(i, j, ink);
    }
}

// See gfx.h.
void gfx_dotted(int x, int y, int length, bool vertical, ink_t ink)
{
    for (int i = 0; i < length; i += 4) gfx_pixel(vertical ? x : x + i, vertical ? y + i : y, ink);
}

// See gfx.h.
void gfx_line(int x0, int y0, int x1, int y1, int thickness, ink_t ink)
{
    int steps = abs(x1 - x0) > abs(y1 - y0) ? abs(x1 - x0) : abs(y1 - y0);
    for (int i = 0; i <= steps; i++) {
        int x = steps ? x0 + (int)lround((double)(x1 - x0) * i / steps) : x0;
        int y = steps ? y0 + (int)lround((double)(y1 - y0) * i / steps) : y0;
        gfx_rect(x - (thickness - 1) / 2, y - (thickness - 1) / 2, thickness, thickness, ink);
    }
}

// See gfx.h.
void gfx_disc(int cx, int cy, int r, ink_t ink)
{
    for (int y = -r; y <= r; y++) {
        for (int x = -r; x <= r; x++) {
            if (x * x + y * y <= r * r + r / 2) gfx_pixel(cx + x, cy + y, ink);
        }
    }
}

// See gfx.h.
void gfx_polygon(const float *xy, int points, ink_t ink)
{
    float top = xy[1], bottom = xy[1];
    for (int i = 1; i < points; i++) {
        top = fminf(top, xy[2 * i + 1]);
        bottom = fmaxf(bottom, xy[2 * i + 1]);
    }
    for (int y = (int)floorf(top); y <= (int)ceilf(bottom); y++) {
        float cross[16];
        int n = 0;
        const float cy = (float)y + 0.5f;
        for (int i = 0; i < points && n < 16; i++) {
            const float *a = &xy[2 * i], *b = &xy[2 * ((i + 1) % points)];
            if ((a[1] <= cy) != (b[1] <= cy)) cross[n++] = a[0] + (cy - a[1]) / (b[1] - a[1]) * (b[0] - a[0]);
        }
        for (int i = 1; i < n; i++) { // insertion sort; n is tiny
            for (int j = i; j > 0 && cross[j] < cross[j - 1]; j--) {
                float t = cross[j];
                cross[j] = cross[j - 1];
                cross[j - 1] = t;
            }
        }
        for (int i = 0; i + 1 < n; i += 2) {
            for (int x = (int)ceilf(cross[i] - 0.5f); (float)x + 0.5f < cross[i + 1]; x++) gfx_pixel(x, y, ink);
        }
    }
}

// Decodes one UTF-8 character.
// text: position in a string, advanced past the character; must not be at the NUL.
// Returns: its code point, or 0xFFFD for a malformed byte.
static uint32_t next_code(const char **text)
{
    const uint8_t *s = (const uint8_t *)*text;
    int extra = s[0] < 0x80 ? 0 : (s[0] >> 5) == 6 ? 1 : (s[0] >> 4) == 14 ? 2 : (s[0] >> 3) == 30 ? 3 : -1;
    if (extra < 0) {
        (*text)++;
        return 0xFFFD;
    }
    uint32_t code = extra == 0 ? s[0] : s[0] & (0x3F >> extra);
    for (int i = 1; i <= extra; i++) {
        if ((s[i] & 0xC0) != 0x80) {
            *text += i;
            return 0xFFFD;
        }
        code = code << 6 | (s[i] & 0x3F);
    }
    *text += extra + 1;
    return code;
}

// Finds a character's glyph. font: where to look; receives the one that has it,
// which may be its `more`. code: the character.
// Returns: the glyph, or NULL if neither has it.
static const font_glyph_t *find_glyph(const font_t **font, uint32_t code)
{
    const font_glyph_t *glyphs = (*font)->glyphs;
    int low = 0, high = (*font)->count - 1;
    while (low <= high) {
        int mid = (low + high) / 2;
        if (glyphs[mid].code == code) return &glyphs[mid];
        if (glyphs[mid].code < code) low = mid + 1;
        else high = mid - 1;
    }
    if ((*font)->more == NULL) return NULL;
    *font = (*font)->more;
    return find_glyph(font, code);
}

// See gfx.h.
int gfx_text_width(const font_t *font, const char *text)
{
    int width = 0;
    while (*text != '\0') {
        const font_t *from = font;
        const font_glyph_t *glyph = find_glyph(&from, next_code(&text));
        if (glyph != NULL) width += glyph->advance;
    }
    return width;
}

// See gfx.h.
void gfx_text(int x, int baseline, const font_t *font, ink_t ink, align_t align, const char *text)
{
    if (align != ALIGN_LEFT) x -= gfx_text_width(font, text) / (align == ALIGN_CENTER ? 2 : 1);
    while (*text != '\0') {
        const font_t *from = font;
        const font_glyph_t *glyph = find_glyph(&from, next_code(&text));
        if (glyph == NULL) continue;
        const int stride = (glyph->w + 7) / 8;
        for (int row = 0; row < glyph->h; row++) {
            const uint8_t *bits = from->bitmap + glyph->offset + row * stride;
            for (int column = 0; column < glyph->w; column++) {
                if (bits[column / 8] & (0x80 >> (column % 8))) {
                    gfx_pixel(x + glyph->x + column, baseline + glyph->y + row, ink);
                }
            }
        }
        x += glyph->advance;
    }
}

// Shortens a text in place until it fits, ending it with an ellipsis.
// text: TEXT_MAX bytes. max_width: pixels. Returns: nothing (void).
static void shorten(char *text, int max_width, const font_t *font)
{
    if (gfx_text_width(font, text) <= max_width) return;
    size_t length = strlen(text);
    if (length > TEXT_MAX - sizeof(ELLIPSIS)) length = TEXT_MAX - sizeof(ELLIPSIS);
    do {
        while (length > 0 && ((uint8_t)text[--length] & 0xC0) == 0x80) {} // back over one character
        while (length > 0 && text[length - 1] == ' ') length--;
        strcpy(text + length, ELLIPSIS);
    } while (length > 0 && gfx_text_width(font, text) > max_width);
}

// Copies text into a TEXT_MAX buffer, cutting it if needed. Returns: nothing (void).
static void copy(char *out, const char *text, size_t length)
{
    if (length > TEXT_MAX - 1) length = TEXT_MAX - 1;
    memcpy(out, text, length);
    out[length] = '\0';
}

// See gfx.h.
void gfx_text_fit(int x, int baseline, int max_width, const font_t *font, ink_t ink, align_t align, const char *text)
{
    char line[TEXT_MAX];
    copy(line, text, strlen(text));
    shorten(line, max_width, font);
    gfx_text(x, baseline, font, ink, align, line);
}

// Whether a character is Chinese, or its punctuation, so that a line may break
// beside it. code: the character. Returns: true if so.
static bool chinese(uint32_t code)
{
    return code >= 0x2E80;
}

// Finds where the next piece of a text that can't be broken ends. Lines break at
// spaces and beside Chinese characters, but not before closing punctuation or
// after opening punctuation. text: the text. at: where the piece, or the spaces
// before it, starts. Returns: its end, in bytes from the start of text.
static size_t next_break(const char *text, size_t at)
{
    // Fullwidth ! ) , . : ; ? and the ideographic comma and full stop; ( and the left quote.
    static const uint32_t CLOSING[] = {0xFF01, 0xFF09, 0xFF0C, 0xFF0E, 0xFF1A, 0xFF1B, 0xFF1F, 0x3001, 0x3002, 0x201D};
    static const uint32_t OPENING[] = {0xFF08, 0x201C};
    const char *p = text + at + strspn(text + at, " ");
    while (*p != '\0' && *p != ' ') {
        const uint32_t code = next_code(&p);
        if (*p == '\0' || *p == ' ') break;
        const char *after = p;
        const uint32_t next = next_code(&after);
        bool may = chinese(code) || chinese(next);
        for (size_t i = 0; i < sizeof(CLOSING) / sizeof(CLOSING[0]); i++) may = may && next != CLOSING[i];
        for (size_t i = 0; i < sizeof(OPENING) / sizeof(OPENING[0]); i++) may = may && code != OPENING[i];
        if (may) break;
    }
    return (size_t)(p - text);
}

// See gfx.h.
int gfx_text_wrap(int x, int baseline, int max_width, int max_lines, const font_t *font, ink_t ink, align_t align,
                  const char *text)
{
    int lines = 0;
    while (*text != '\0' && lines < max_lines) {
        char line[TEXT_MAX];
        size_t used = 0; // bytes that fit on this line, up to where it can break
        while (lines + 1 < max_lines) {
            const size_t end = next_break(text, used);
            copy(line, text, end);
            if (gfx_text_width(font, line) > max_width) break;
            used = end;
            if (text[end] == '\0') break;
        }
        // The last line takes everything left; a word too long for a line is cut.
        if (used == 0) used = lines + 1 == max_lines ? strlen(text) : next_break(text, 0);
        copy(line, text, used);
        shorten(line, max_width, font);
        gfx_text(x, baseline + lines * font->line_height, font, ink, align, line);
        lines++;
        text += used;
        while (*text == ' ') text++;
    }
    return lines;
}

// See gfx.h.
uint32_t gfx_hash(void)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0, size = gfx_bytes(); i < size; i++) hash = (hash ^ s_buffer[i]) * 16777619u;
    return hash;
}
