#!/usr/bin/env python3
# seeed_studio/shared/epaper_app/tools/gen_fonts.py
# Purpose:
#   Generates the e-paper displays' fonts (../fonts/font_<size>.c) from Montserrat Medium,
#   and its Chinese ones (font_zh_<size>.c) from Noto Sans SC.
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
"""Generates fonts/font_<size>.c from Montserrat-Medium.ttf, and font_zh_<size>.c from Noto Sans SC.

E-paper pixels are either inked or not, so the glyphs are rasterized at one
bit per pixel with FreeType's monochrome hinting, which gives cleaner edges
than thresholding an anti-aliased font.

Requires Pillow. A dev-time tool only: the generated files are checked in.

The Chinese fonts only have the characters the translations use, so run this
again after changing them. Get NotoSansSC-Medium.otf and NotoSansSC-DemiLight.otf
from https://github.com/notofonts/noto-cjk (Sans/SubsetOTF/SC, version 2.004).

Usage (from the repo root):
    python3 seeed_studio/shared/epaper_app/tools/gen_fonts.py \\
        ../SenseCAP_Indicator_ESP32/components/lvgl/scripts/built_in_font/Montserrat-Medium.ttf \\
        DIRECTORY_WITH_NOTO_SANS_SC seeed_studio/shared/epaper_app/fonts
"""

import os
import re
import sys

from PIL import Image, ImageDraw, ImageFont

# Every character the translated interface can use: ASCII, Latin-1, the French
# ligatures, and typographic punctuation. Must be ascending (looked up by
# binary search).
FULL = (list(range(0x20, 0x7F)) + list(range(0xA0, 0x100))
        + [0x152, 0x153, 0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2026, 0x2212])
# The two largest sizes only ever show a temperature.
DIGITS = sorted(ord(c) for c in "-.0123456789CF\u00b0")
# Pixel sizes to generate, each with its characters.
SIZES = {15: FULL, 18: FULL, 24: FULL, 36: FULL, 56: DIGITS, 104: DIGITS}

# The Chinese font that goes with each size but the two largest: its weight and pixel
# size. Chinese needs more pixels than Latin, and lighter strokes when small.
CHINESE = {15: ("DemiLight", 16), 18: ("Medium", 20), 24: ("Medium", 25), 36: ("Medium", 36)}
# Where the Chinese text is, with its characters written as octal escapes.
CHINESE_TEXT = ("seeed_studio/shared/weather_core/format/i18n_strings_zh.c",
                "seeed_studio/shared/weather_core/format/i18n.c")


def chinese_characters():
    """Finds the Chinese characters and punctuation in CHINESE_TEXT.

    Returns:
        Their code points, ascending.

    Raises:
        OSError: if a file can't be read, such as when not run from the repo root.
    """
    found = set()
    for path in CHINESE_TEXT:
        with open(path, encoding="utf-8") as f:
            for run in re.findall(r"(?:\\[0-7]{3})+", f.read()):
                text = bytes(int(octal, 8) for octal in run.split("\\")[1:]).decode("utf-8")
                found.update(ord(c) for c in text if ord(c) >= 0x2E80)
    return sorted(found)


def write_font(ttf_path, size, out_dir, chinese=None):
    """Writes font_<size>.c or font_zh_<size>.c.

    Args:
        ttf_path: path to the font.
        size: size it's named after, a key of SIZES.
        out_dir: directory for the .c file.
        chinese: for font_zh_<size>.c, its characters; ttf_path is then Noto Sans SC.

    Returns:
        None.

    Raises:
        OSError: if the TTF can't be read or the output can't be written.
    """
    name, more = str(size), f"&FONT_ZH_{size}" if size in CHINESE else "NULL"
    title, notice = "Montserrat Medium", "2011 The Montserrat Project Authors"
    characters = SIZES[size]
    if chinese:
        weight, size = CHINESE[size]
        name, more, characters = f"zh_{name}", "NULL", chinese
        title, notice = f"Noto Sans SC {weight}", "2014-2021 Adobe (http://www.adobe.com/)"
    font = ImageFont.truetype(ttf_path, size)
    bitmap, glyphs = [], []
    for cp in characters:
        canvas = Image.new("1", (size * 3, size * 3), 0)
        draw = ImageDraw.Draw(canvas)
        draw.fontmode = "1"
        draw.text((size, size * 2), chr(cp), font=font, fill=1, anchor="ls")
        left, top, right, bottom = canvas.getbbox() or (size, size * 2, size, size * 2)
        glyphs.append((cp, len(bitmap), right - left, bottom - top, left - size, top - size * 2,
                       round(font.getlength(chr(cp)))))
        for y in range(top, bottom):
            for x in range(left, right, 8):
                byte = 0
                for bit in range(8):
                    if x + bit < right and canvas.getpixel((x + bit, y)):
                        byte |= 0x80 >> bit
                bitmap.append(byte)
    ascent, descent = font.getmetrics()
    cap = -font.getbbox("H", anchor="ls")[1]
    path = f"font_{name}.c"
    lines = [
        f"// seeed_studio/shared/epaper_app/fonts/{path}",
        "// Purpose:",
        f"//   {title} at {size} px, one bit per pixel. GENERATED by",
        "//   seeed_studio/shared/epaper_app/tools/gen_fonts.py; don't edit by hand.",
        f"// Font Copyright {notice}, SIL Open Font License 1.1.",
        "// Copyright (c) 2026 David Mercer",
        "// SPDX-License-Identifier: OFL-1.1",
        '#include "fonts/fonts.h"',
        "",
        "// Glyph pixels: rows padded to whole bytes, leftmost pixel in the high bit.",
        "static const uint8_t BITMAP[] = {",
    ]
    for i in range(0, len(bitmap), 20):
        lines.append("    " + ",".join(f"0x{b:02x}" for b in bitmap[i:i + 20]) + ",")
    lines += ["};", "", "// Glyph metrics, ascending by code point.", "static const font_glyph_t GLYPHS[] = {"]
    lines += ["    {" + ", ".join(str(v) for v in g) + "}," for g in glyphs]
    lines += ["};", "", "// See fonts.h.",
              f"const font_t FONT_{name.upper()} = {{BITMAP, GLYPHS, {len(glyphs)}, {ascent}, {ascent + descent}, {cap}, {more}}};", ""]
    with open(os.path.join(out_dir, path), "w", encoding="utf-8") as f:
        f.write("\n".join(lines))
    print(f"{path}: {len(glyphs)} glyphs, {len(bitmap)} bytes")


def main():
    """Entry point: argv[1] is Montserrat, argv[2] the directory with Noto Sans SC, argv[3] the output directory.

    Returns:
        None.

    Raises:
        SystemExit: with the usage text, unless given exactly three arguments.
        OSError: from write_font().
    """
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    for size in SIZES:
        write_font(sys.argv[1], size, sys.argv[3])
    for size, (weight, _) in CHINESE.items():
        write_font(os.path.join(sys.argv[2], f"NotoSansSC-{weight}.otf"), size, sys.argv[3], chinese_characters())


if __name__ == "__main__":
    main()
