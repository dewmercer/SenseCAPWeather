// seeed_studio/shared/epaper_app/ui/qr.c
// Purpose:
//   Implementation of ui/qr.h.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "ui/qr.h"

#include "third_party/qrcodegen/qrcodegen.h"
#include "ui/gfx.h"

// Largest QR code version used; 5 has 37 modules a side.
#define VERSION_MAX 5

// See qr.h.
int qr_draw(int x, int y, int box, const char *text)
{
    uint8_t code[qrcodegen_BUFFER_LEN_FOR_VERSION(VERSION_MAX)], scratch[sizeof(code)];
    if (!qrcodegen_encodeText(text, scratch, code, qrcodegen_Ecc_LOW, qrcodegen_VERSION_MIN, VERSION_MAX, qrcodegen_Mask_AUTO, true)) {
        return 0;
    }
    const int size = qrcodegen_getSize(code), scale = box / size;
    for (int row = 0; row < size; row++) {
        for (int column = 0; column < size; column++) {
            if (qrcodegen_getModule(code, column, row)) gfx_rect(x + column * scale, y + row * scale, scale, scale, INK_BLACK);
        }
    }
    return size * scale;
}
