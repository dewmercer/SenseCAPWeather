# 2.9-inch four-colour e-paper display: design

Approved 2026-12-31, for USB power first.

## Intent

A small, at-a-glance version of the e-paper displays, from three separate Seeed parts:
[XIAO ESP32-S3 Plus](https://www.seeedstudio.com/Seeed-Studio-XIAO-ESP32S3-Plus-p-6361.html),
[ePaper Driver Board for XIAO](https://www.seeedstudio.com/ePaper-breakout-Board-for-XIAO-V2-p-6374.html) and
[2.9" quadruple-colour panel](https://www.seeedstudio.com/2-9-Quadruple-Color-ePaper-Display-with-128x296-Pixels-p-5783.html).

## Goals

- Readings, forecast and alerts that are legible at 296x128 in black, white, yellow and red.
- Setup, web settings, units, reading order and the eight translations as on the other e-paper displays.
- The reTerminal's and the 7.5-inch kit's pages don't change by a pixel.

## Non-goals

Battery power (later), charts, records, sun and moon, wind rose, partial refresh, phone app changes, a release.

## Hardware

From the driver board's v1.0 schematic, Seeed's wiki and the panel's datasheet (GDEY029F51, JD79661 controller):

| Signal | XIAO pin | GPIO |
|---|---|---|
| Panel RESET / CS / BUSY / DC | D0 / D1 / D2 / D3 | 1 / 2 / 3 / 4 |
| Panel SCK / MOSI | D8 / D10 | 7 / 9 |
| BOOT button, active low | | 0 |
| User LED, active low | | 21 |

- The panel's supply is always on, and the board has no buttons.
- The battery reaches the XIAO through the charger's (ETA9740) 5 V output. Nothing measures it.
- A refresh takes about 25 s. Operating range 0 to 40 °C. Refresh at least every 24 hours.
- BUSY is low while busy. 128x296, portrait, two bits a pixel: black 0, white 1, yellow 2, red 3.

## Approaches

1. **A board directory, and small-screen pages in the shared app (chosen).** One copy of setup, updates and settings.
2. A separate app: duplicates all of those.
3. Scaling the 800x480 pages: illegible.

## Design

- `seeed_studio/xiao29/` holds the pins, screen driver, profile and build files.
- The profile gives the screen's size and number of inks. `gfx` draws at that size, and `pages.c` picks the small
  pages (`ui/small_*.c`) below 800 pixels wide.
- **Power:** always treated as on USB. It never sleeps and the web page stays on.
- **Pages, in a fixed order:** Dashboard, Readings, Forecast, About. Charts are skipped. The web page leaves out charts,
  page order and the battery interval.
- **Dashboard:** large temperature with feels-like and 24-hour range, and the next three readings in the user's order.
  One banner, for the most important notice. **Readings:** the next eight.
- **BOOT:** a press changes page; held for five seconds, it starts setup.
- **Setup:** two QR codes with the network, password, address and PIN. Pairing from the phone works, listed as
  "reTerminal E1002" as on the 7.5-inch kit.
- **Colour:** red for severe alerts, yellow for others and for the sun. Blue and green print black.
- Data credits stay on every page that shows the data, as CC BY 4.0 requires.

## Done

It builds, the other three firmwares still build, the host tests pass and draw every page, and the documents say it
hasn't been run on the device. Flashing waits for the user's request.
