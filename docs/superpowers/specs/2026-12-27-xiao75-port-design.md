# reTerminal firmware on the TRMNL 7.5" (OG) DIY Kit: design

Approved 2026-12-27.

## Intent

The same station display as the reTerminal E1002, on Seeed's cheaper black-and-white
[TRMNL 7.5" (OG) DIY Kit](https://www.seeedstudio.com/TRMNL-7-5-Inch-OG-DIY-Kit-p-6481.html)
(XIAO ESP32-S3 Plus on the XIAO ePaper display board).

## Goals

- All pages, setup (browser and phone), web settings page and schedule as on the reTerminal.
- Readable in solid black and white.
- Usable on battery or on a wall charger.

## Non-goals

Grey levels, partial refresh, phone app changes, a release, TRMNL's own service.

## Hardware

From Seeed's wiki and the v1.0 schematic
(`XIAO_ePaper_driver_board_sch.pdf`):

| Signal | GPIO | Notes |
|---|---|---|
| Panel SCK / MOSI / CS | 7 / 9 / 44 | |
| Panel DC / RESET / BUSY | 10 / 38 / 4 | BUSY low while busy |
| Panel and flash power (PWR_EN) | 43 | high to power. Also UART0 TX, so the console is on USB |
| Buttons 1 / 2 / 3 | 2 / 3 / 5 | active low, external pull-ups |
| Battery ADC / enable | 1 / 6 | divide by two |
| XIAO user LED | 21 | active low |

16 MB flash, 8 MB octal PSRAM. Panel GDEY075T7 (UC8179), 800x480. No temperature
sensor. v1.0 has an ETA6003 charger with no data lines. Seeed says units from
November 2025 have an SY6974B, but publishes no schematic for them.

## Approaches

1. **A new folder compiling the reTerminal's sources in place (chosen).** Fixes reach both;
   the released firmware's behaviour is untouched. Needs small seams in shared files.
2. A build switch inside `seeed_studio/reterminal/`: fewer files, more risk to the released firmware.
3. A copy: every fix made twice.

## Design

- `seeed_studio/xiao75/` holds pins, panel driver, power and buttons differences and its own build files.
  `seeed_studio/reterminal/` sources are shared. PolyForm Noncommercial, as `seeed_studio/reterminal/`.
- Pages keep drawing into the six-ink buffer. The panel driver turns it into one bit per
  pixel; yellow items are changed where they would otherwise vanish.
- No indoor tiles.
- Buttons: the three are left, right and green.
- Pairing keeps the `PROV_E1002_` Bluetooth name, so current apps work; they list it
  as "reTerminal E1002".
- Power: "external power" means a computer on USB, or the new "Always on" web setting
  (off by default) for a wall charger. Below the battery threshold the battery-empty
  rule still applies.

## Left to the builder

Which button is which, the form of the yellow treatments, and how the shared files are split.

## Done

It builds, the reTerminal still builds, host tests pass and draw every page in black and
white, and it has been flashed to the user's unit (asking first).
