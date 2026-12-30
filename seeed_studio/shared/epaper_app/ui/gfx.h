// seeed_studio/shared/epaper_app/ui/gfx.h
// Purpose:
//   Drawing primitives, straight into the six-colour panel's own pixel format. A
//   black-and-white panel gets the same picture, reduced by gfx_row_bits().
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "fonts/fonts.h"

// Panel size, pixels. Fixed.
#define GFX_WIDTH 800
#define GFX_HEIGHT 480
// Size of a full picture, bytes: two pixels to a byte, the left one in the high nibble.
#define GFX_BYTES (GFX_WIDTH * GFX_HEIGHT / 2)

// The panel's inks, with the values its controller uses.
typedef enum {
    INK_BLACK = 0,
    INK_WHITE = 1,
    INK_YELLOW = 2,
    INK_RED = 3,
    INK_BLUE = 5,
    INK_GREEN = 6,
} ink_t;

// Which end of a text sits at the x given.
typedef enum { ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT } align_t;

// Whether an ink prints black on a black-and-white screen: every ink but white
// and yellow, which are too light. ink: any ink. Returns: true for black.
bool gfx_ink_black(ink_t ink);

// Packs one row of a picture for a black-and-white panel, a bit a pixel, the
// leftmost in the highest bit, set for black (gfx_ink_black()).
// picture: GFX_BYTES bytes. y: 0..GFX_HEIGHT-1. out: receives the row. Returns: nothing (void).
void gfx_row_bits(const uint8_t *picture, int y, uint8_t out[GFX_WIDTH / 8]);

// Size of the header that turns a picture into a BMP file, bytes.
#define GFX_BMP_HEADER 118

// Writes the header of a 16-colour BMP file. A picture's GFX_BYTES bytes follow
// it unchanged, as BMP packs pixels the same way. out: receives it. colour:
// true for roughly the six-colour panel's colours, false for black and white as
// gfx_ink_black() has it. Returns: nothing (void).
void gfx_bmp_header(uint8_t out[GFX_BMP_HEADER], bool colour);

// Sets the buffer later calls draw into.
// buffer: GFX_BYTES bytes, owned by the caller. Returns: nothing (void).
void gfx_set_target(uint8_t *buffer);

// Fills the picture with one ink. Returns: nothing (void).
void gfx_clear(ink_t ink);

// Sets one pixel; positions off the panel are ignored. Returns: nothing (void).
void gfx_pixel(int x, int y, ink_t ink);

// Reads one pixel. x: 0..GFX_WIDTH-1. y: 0..GFX_HEIGHT-1. Returns: its ink.
ink_t gfx_get(int x, int y);

// Fills a rectangle; w or h of 0 or less draws nothing. Returns: nothing (void).
void gfx_rect(int x, int y, int w, int h, ink_t ink);

// A dotted horizontal or vertical grid line, one pixel in four.
// x, y: start. length: pixels. vertical: direction. Returns: nothing (void).
void gfx_dotted(int x, int y, int length, bool vertical, ink_t ink);

// A straight line. thickness: pixels, 1 or more. Returns: nothing (void).
void gfx_line(int x0, int y0, int x1, int y1, int thickness, ink_t ink);

// A filled circle. r: radius, pixels, 0 or more. Returns: nothing (void).
void gfx_disc(int cx, int cy, int r, ink_t ink);

// A filled polygon (even-odd rule).
// xy: x,y pairs. points: number of pairs, 3 to 16. Returns: nothing (void).
void gfx_polygon(const float *xy, int points, ink_t ink);

// Width of a text in pixels. text: UTF-8; characters the font lacks count as 0.
int gfx_text_width(const font_t *font, const char *text);

// Draws one line of text.
// x: the end `align` names. baseline: y of the baseline. Returns: nothing (void).
void gfx_text(int x, int baseline, const font_t *font, ink_t ink, align_t align, const char *text);

// Draws one line, shortened with an ellipsis if it's wider than max_width.
// Returns: nothing (void).
void gfx_text_fit(int x, int baseline, int max_width, const font_t *font, ink_t ink, align_t align, const char *text);

// Draws text wrapped at spaces, and between Chinese characters; the last allowed line is shortened to fit.
// baseline: of the first line. max_lines: 1 or more.
// Returns: the number of lines drawn.
int gfx_text_wrap(int x, int baseline, int max_width, int max_lines, const font_t *font, ink_t ink, align_t align,
                  const char *text);

// A checksum of the picture, to tell whether it changed. Returns: 32-bit FNV-1a hash.
uint32_t gfx_hash(void);
