// seeed_studio/shared/epaper_app/ui/qr.h
// Purpose:
//   Draws QR codes.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

// Draws a QR code in black, as large as fits. The background must be white
// already, including a margin of 4 modules all round.
// x, y: top left corner. box: longest side allowed, pixels.
// text: what it encodes, up to 106 bytes.
// Returns: the side drawn, pixels, or 0 if the text doesn't fit.
int qr_draw(int x, int y, int box, const char *text);
