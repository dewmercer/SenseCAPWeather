# SenseCAP Weather for a 2.9-inch four-colour e-paper display

The [reTerminal E1002 firmware](../reterminal/README.md) on a small display you put together
from Seeed's parts, with pages of its own for the 296×128 black, white, yellow and red screen.

| | |
|---|---|
| ![The Dashboard page](docs/images/dashboard.png) | ![The page with the other readings](docs/images/readings.png) |
| ![The Forecast page](docs/images/forecast.png) | ![The setup screen](docs/images/setup.png) |

These were drawn on a computer, with made-up readings.

## Status

**Builds, and its pages have been drawn on a computer. It has not yet run on the device.**
["To check on a device"](#to-check-on-a-device) lists what's assumed.

It's **for USB power only** so far. Nothing on the board can measure a battery or tell one from a
charger, so the firmware always behaves as if it's plugged in and never sleeps. On a battery it
would run it down without any warning.

## Parts

- [XIAO ESP32-S3 Plus](https://www.seeedstudio.com/Seeed-Studio-XIAO-ESP32S3-Plus-p-6361.html)
- [ePaper Driver Board for XIAO V2](https://www.seeedstudio.com/ePaper-breakout-Board-for-XIAO-V2-p-6374.html)
- [2.9" quadruple-colour e-paper display, 128×296](https://www.seeedstudio.com/2-9-Quadruple-Color-ePaper-Display-with-128x296-Pixels-p-5783.html)

**Seeed's ePaper *Breakout* Board looks similar but won't work.** It connects the screen's BUSY
signal to a different pin.

Put the XIAO on the board the way the board's markings show, and push the screen's ribbon cable
into the connector before closing its latch. Do this with the USB cable unplugged.

## Using it

Setting up is as for the reTerminal: see [Setting it up](../reterminal/USING.md#setting-it-up).
Scan code **1** to join the display's own Wi-Fi network, then code **2** for the page where you
enter your details. The phone app works too, and lists it as "reTerminal E1002" so that current
app versions can pair it.

| To | Do this |
|---|---|
| Change page | Press **BOOT** on the XIAO. Several quick presses skip pages |
| Set it up again | Hold **BOOT** for five seconds |
| Change settings | Open the address on the About page, or scan its code. It works whenever the display is on |

Don't hold BOOT while plugging in or resetting. That starts the chip's own flashing mode, and the
screen won't change until you reset it.

The screen flashes for about 30 seconds each time it changes. The XIAO's light shows that a press
was noticed.

| Page | Shows |
|---|---|
| Dashboard | The temperature, feels-like, the day's range, and the next three readings. A notice goes across the top: red for a severe alert, yellow for a lesser one, black for a lost connection or a problem with the station |
| Readings | The next eight readings |
| Forecast | Five days |
| About | The version, the settings address and PIN, and credits |

The readings are in the order set in the phone app. There are no charts, and no Sun & Moon,
Records or Wind Rose cards: there isn't room. Long names are cut short with "…".

## Installing it

[The flashing guide](../FLASHING.md) has the steps for Mac, Windows and Linux. No release includes
this display yet, so for now [build it yourself](../FLASHING.md#build-it-yourself):

```
cd seeed_studio/xiao29
idf.py set-target esp32s3
idf.py build
idf.py -p <PORT> flash monitor
```

**Only ESP-IDF 5.x is supported (5.1 or later); 6.x doesn't work.** Use 5.3.5.

Tests cover every e-paper display: `bash seeed_studio/shared/host_tests/run.sh [DIRECTORY]`.
This one's pages are saved in `DIRECTORY/xiao29`.

## How it differs inside

The app is the reTerminal's, in [`../shared/epaper_app/`](../shared/README.md), on top of
`../shared/device_web/` and `../shared/weather_core/`. **After changing any of them, build every
firmware that uses it.** `main/` holds only what's particular to this display:

| Difference | Where |
|---|---|
| The board: one button, no battery or sensor | `main/main.c` |
| Pins | `main/board/board_pins.h` |
| Screen | `main/board/epd_jd79661.c` |
| The screen's size and inks, and text | `main/profile.c` |
| Pages | `../shared/epaper_app/ui/small_pages.c`, used for any screen narrower than 800 pixels |

The panel is upright, 128 wide and 296 tall, so the driver turns the picture a quarter turn
(`gfx_portrait_row()`).

## To check on a device

- That the picture is the right way up and not mirrored, and the four colours are right.
- That BOOT changes page, and holding it opens setup.
- That a refresh finishes within the minute the driver allows.
- Which panel Seeed is shipping. The driver is for the GDEY029F51 (JD79661 controller). The newer
  GDEY029F52 has the same size and controller and should work too.
- That the small text is easy enough to read.

## Licence

The same as the reTerminal firmware's: the
[PolyForm Noncommercial License 1.0.0](../LICENSE), with the notices in [NOTICE](../NOTICE).
**Commercial use or distribution needs a separate written agreement with David Mercer:** ask
through the [GitHub repo](https://github.com/dewmercer/SenseCAPWeather). The screen driver follows
[Adafruit's EPD library](https://github.com/adafruit/Adafruit_EPD) (MIT).
[THIRD_PARTY_LICENSES.txt](THIRD_PARTY_LICENSES.txt) has the full notices; after changing what the
firmware links, build and run
`python3 scripts/licenses/make_firmware_licenses.py xiao29 seeed_studio/xiao29/build`.
