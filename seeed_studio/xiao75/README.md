# SenseCAP Weather for Seeed's 7.5-inch black-and-white e-paper kit

The [reTerminal E1002 firmware](../reterminal/README.md), running on Seeed's
[TRMNL 7.5" (OG) DIY Kit](https://www.seeedstudio.com/TRMNL-7-5-Inch-OG-DIY-Kit-p-6481.html):
a XIAO ESP32-S3 Plus on the XIAO ePaper display board, with a black-and-white
800×480 screen, three buttons and a 2000 mAh battery.

Flashing it replaces the TRMNL firmware the kit is made for. This project isn't
connected with TRMNL.

## Status

**Builds, and its pages have been drawn on a computer. It has not yet run on the
kit.** "To check on a device" lists what's assumed.

## Using it

[The reTerminal's user guide](../reterminal/USING.md) applies, with these
differences:

| | On this kit |
|---|---|
| Buttons | Button 1 and button 2 change page. Button 3 does what the green button does |
| Screen | Black and white, and a redraw takes seconds rather than half a minute |
| Indoor readings | None; the board has no sensor |
| In the phone app | Listed as "reTerminal E1002", so that current app versions can pair it |
| Its own setup network | `Weather-xxxxxx` |

### Power

The board can tell that it's connected to a computer, but **not to a wall
charger**. On a charger it behaves as on battery: it sleeps between updates, and
the web settings page is off until you press button 3 on the About page.

If it stays plugged in, turn on **Always On (Wall Charger)** on that web page. It
then updates as on USB power and stays awake. Turn it off before running on the
battery, which it would drain quickly.

## Installing a release

Each [release](https://github.com/dewmercer/SenseCAPWeather/releases) from 1.4.1
has `SenseCAP-Weather-<version>-7.5inch-kit-full.bin`, for a first install at
`0x0`, and `-app.bin`, which updates a kit already running this firmware at
`0x10000` and keeps its settings.

[The flashing guide](../FLASHING.md) has the steps for Mac, Windows and Linux,
including backing up the original firmware and going back to it.

## Build

**Only ESP-IDF 5.x is supported (5.1 or later); 6.x doesn't work.**

Use ESP-IDF 5.3.5. 5.5.4 also builds it, but hasn't been tried on a device. The build refuses 6.0 and later.

```
cd seeed_studio/xiao75
idf.py set-target esp32s3
idf.py build
```

To keep the firmware the kit came with, back it up first:

```
esptool.py --chip esp32s3 -p <PORT> read_flash 0x0 0x1000000 xiao75-original.bin
```

Then `idf.py -p <PORT> flash monitor`. A sleeping device isn't on USB: hold
**BOOT** on the XIAO, press **RESET**, let go of BOOT, and then flash.

Tests cover both e-paper displays: `bash seeed_studio/shared/host_tests/run.sh [DIRECTORY]`.
This kit's pages are saved in `DIRECTORY/xiao75`.

## How it differs inside

The app is the reTerminal's, in [`../shared/epaper_app/`](../shared/README.md), on top of
`../shared/device_web/` and `../shared/weather_core/`. **After changing any of them, build every firmware that uses it.**
`main/` holds only what's particular to the kit:

| Difference | Where |
|---|---|
| The board | `main/main.c`: buttons and light, no indoor sensor, and how it notices a computer on USB |
| Pins | `main/board/board_pins.h` |
| Screen | `main/board/epd_uc8179.c`: full redraws only, no grey levels |
| Text, and Always On being a setting | `main/profile.c` |
| Drawing | Every ink but white and yellow prints black (`gfx_ink_black()`) |

## To check on a device

- That the screen draws the right way round and not inverted.
- Which physical button is 1, 2 and 3.
- That a computer on USB is noticed, and Always On works on a charger.
- Units sold from November 2025 have a different charger chip (SY6974B), which
  may be able to report a wall charger. Seeed hasn't published its wiring.
- The battery reading, sleep current and battery life.

## Licence

The same as the reTerminal firmware's: the
[PolyForm Noncommercial License 1.0.0](../LICENSE), with the notices in
[NOTICE](../NOTICE). **Commercial use or distribution needs a separate written
agreement with David Mercer:** ask through the
[GitHub repo](https://github.com/dewmercer/SenseCAPWeather). The screen driver
follows [Waveshare's e-Paper library](https://github.com/waveshareteam/e-Paper)
(MIT). [THIRD_PARTY_LICENSES.txt](THIRD_PARTY_LICENSES.txt) has the full notices;
after changing what the firmware links, build and run
`python3 scripts/licenses/make_firmware_licenses.py xiao75 seeed_studio/xiao75/build`.
