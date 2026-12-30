# SenseCAP Weather for the reTerminal E1002

Firmware for Seeed's [reTerminal E1002](https://wiki.seeedstudio.com/getting_started_with_reterminal_e1002/):
an ESP32-S3 with a 7.3-inch, 800×480, six-colour e-paper screen, three buttons
and a battery. It shows the same station data as the phone apps on four pages, plus an About page.

**To set it up and use it, see [USING.md](USING.md).** This file is about how it works and how to build it.

## Status

**Runs on a device over USB**: it has been paired from an iPhone, has fetched the
station's data and forecast, and redraws the screen (about 30 seconds).
Running on battery hasn't been tested. "To check on a device" below lists
what's still assumed.

## What it does

| Page | Contents |
|---|---|
| Dashboard | Temperature with feels-like, range and trend; the other readings in your tile order; air quality; indoor temperature and humidity; alerts and station warnings |
| Forecast | The next 24 hours and 7 days |
| Charts | 24 hours of one to four measurements you choose; temperature, pressure, rain and wind to begin with |
| Station | Sun & Moon, Derived, Records, Wind Rose |
| About | Version, copyright, the web settings page's addresses and PIN, a QR code beside them for that page over HTTP, and credits for data and software |

| | On battery | On USB |
|---|---|---|
| Fetches | every 30 minutes, or as often as you choose; at most hourly from 22:00 to 06:00 | every 5 minutes |
| Redraws | after a fetch, if the picture changed | the same, but only about every 30 minutes, or as often as you choose (at most hourly from 22:00 to 06:00), or at once for a new alert if the Dashboard is showing |
| In between | deep sleep, Wi-Fi off | awake, Wi-Fi on |

> **Note:** each screen refresh makes the whole screen flash several times and may
> take up to 30 seconds. This is normal for this kind of colour e-paper. There are
> faster ways to redraw the screen, but they may damage it, so this firmware doesn't
> use them.

Because of that wait, the green LED lights as soon as a button press is seen. To
keep redraws few and prompt:

- Left and right presses less than 0.7 seconds apart, or made during a redraw, share one redraw.
- On USB, left and right work during an automatic fetch; the page is drawn from the
  readings already there. On battery, or after pressing green, the page change waits for
  the fetch and shares its redraw.
- Saving on the web page redraws only if the page on show looks different.

Pressing green always redraws.

- **Left / right:** change page. On battery this uses the saved data, without Wi-Fi.
- **Green:** fetch now. On battery, on the About page: turn on the web settings page for 10 minutes.
- **Green, held for 5 seconds:** set up again. Any button cancels.

You can change the order of the pages on the web settings page or while setting up; About
always comes last. The first page is the one shown after a restart.

If updates fail, the last page stays up; after three failures it's redrawn once
with "No connection since…". Below 5% battery it shows a charge notice and stops
waking itself. After plugging it in, press green to switch to the USB schedule
at once; otherwise it switches at its next wake.

Not included: radar, settings on the device's own screen, SD card, microphone, updates over Wi-Fi.

## Web settings page

The About page shows its addresses, `https://` and `http://` followed by the
device's IP address. It changes the language, the units, the forecast source, the charts, the order of the pages,
how often the screen refreshes, the Wi-Fi network, the SenseCAP station and the page's own PIN. On a device, the page and its certificate
work over both protocols; "To check on a device" lists what hasn't been tried.

- **When it's on:** always on USB; on battery, for 10 minutes after green is
  pressed on the About page, because the device otherwise sleeps with Wi-Fi off.
- **PIN:** four digits. The first is random and shown on the About page. Once
  signed in you can set your own, which the About page doesn't show. If you
  forget it, hold green for 5 seconds to set up again: that makes a new random one.
- **Guessing:** after five wrong PINs in a row it refuses more for a minute, then
  for twice as long after each further one, up to an hour. A sign-in ends after
  10 minutes without use, and each protocol has one at a time.
- **HTTPS:** the certificate is made on the device once it has an IP address and
  the clock is set, for that address. It's saved, and replaced (key included)
  when the address changes or 30 days before its 397 days are up. It's
  self-signed, so browsers warn about it, again after each replacement.
- **HTTP** isn't encrypted: others on the network can read what's sent,
  including the PIN. Wi-Fi and the station's details can therefore only be
  changed over HTTPS.
- **Changing Wi-Fi:** if the new network can't be joined within 20 seconds, the
  device goes back to the old one and the page says so.

- **Language:** the first setting, with its own Save button. The page comes back in
  the chosen language, and so do all the screens. Except in English, it asks browsers
  not to translate it, or some turn it straight back. Setting up again, or pairing with a
  phone, replaces it with the browser's or phone's language.
- **SenseCAP station:** the device EUI, Application ID and API key. The device
  asks SenseCAP for that station's readings with them, and saves them only if it
  gets an answer without an error; then it restarts. The page never shows the
  saved key, and leaving that field empty keeps it.
- **Screen refresh:** 5, 10, 15 or 30 minutes, or 1, 2 or 4 hours, chosen
  separately for battery and USB. On battery the device wakes and turns on
  Wi-Fi for each one, so shorter intervals drain it faster; the page says so.

- **Screen image:** a link, once signed in, to `/screen.bmp`: the picture last sent
  to the panel. It can't show residue, or colours exactly as the panel does.

Pairing again replaces the units and forecast source with the phone's, and keeps
the charts and refresh intervals.

## Build

Needs ESP-IDF 5.3.5 (`install.sh esp32s3`). The build refuses 6.0 and later, which
don't have the Bluetooth pairing component; other 5.x versions are untested. Unlike the Indicator, it needs no
board-support repo from Seeed.

```
cd seeed_studio/reterminal
idf.py set-target esp32s3
idf.py build
```

Before the first flash, back up the original firmware, which Seeed's own app needs:

```
esptool.py --chip esp32s3 -p <PORT> read_flash 0x0 0x2000000 reterminal-original.bin
```

Then `idf.py -p <PORT> flash monitor`.

Tests, on any computer with a C compiler:

```
bash seeed_studio/shared/epaper_app/host_tests/run.sh [DIRECTORY]
```

With `DIRECTORY`, every page is also saved there as a PNG (needs Pillow), and the web page as HTML.

## Layout

This directory holds only what's particular to this display: `main/main.c`, which starts the
application, and `components/epaper_board/board/`, which has the panel driver, the SHT40 and
charger, the pins (`board_pins.h`) and settings (`board_config.h`).

The application is in [`shared/epaper_app/`](../shared/README.md), which
[`xiao75/`](../xiao75/README.md) links too, and what the Indicator also uses is in
`shared/weather_core/`. **Build every firmware that uses a file you change.**

In `shared/epaper_app/`:

| Path | Contents |
|---|---|
| `app.c` | The loop: buttons, updates, redraws, pairing, sleep |
| `update.c` | One update: everything the pages show, into the snapshot |
| `board/` | Buttons, battery and sleep, and what each board provides (`board.h`, `epd.h`) |
| `net/` | The setup network, forecast, NWS alerts, the web server and its certificate |
| `model/` | The snapshot, schedule, tile order, chart choice, page order, pairing settings, web form rules. Host-tested |
| `format/` | Forecast and alert parsing. Host-tested |
| `ui/`, `fonts/` | The pages, drawn straight into the panel's 4-bit buffer; `web_page.c` builds the web page |
| `storage/settings.c` | Saves the settings from pairing and the web page |

The pages read only `snapshot_t`, which stays in RTC memory during deep sleep.
Change `SNAPSHOT_MAGIC` whenever its layout changes. Fonts are generated by
`shared/epaper_app/tools/gen_fonts.py`. Large web responses and parsed JSON go in PSRAM: the
hourly NWS forecast alone is about 160 KB.

## Setting up

Until it has a Wi-Fi network and a station, the device shows a setup screen
offering two ways, both on at once. Holding green for 5 seconds brings it back.

**From a browser.** The device runs its own Wi-Fi network,
`reTerminal-xxxxxx`. The screen has a QR code to join it, one to open the setup
page at `http://192.168.71.1/`, and the network's password and page's PIN as text.

- The page lists nearby networks, strongest first. **Scan Again** looks for them again
  and keeps what's been typed. A hidden network's name can be typed instead. The
  device's radio only sees 2.4 GHz networks.
- The page asks for the Wi-Fi network and the station's EUI, Application ID and
  API key together. The device joins the network, asks SenseCAP for the station's
  readings, saves everything only if both work, then restarts. Otherwise the page says
  what failed and keeps what was typed.
- The page is plain HTTP, but the network is encrypted (WPA2) with a random
  password that's made once, saved, and shown only on the screen.
- The device answers every DNS question on that network with its own address
  (`model/captive_dns.c`), so an Android phone offers the page by itself. An
  iPhone, iPad or Mac would show it in a window that closes when you switch to another app
  to copy a value, so the device answers Apple's internet check instead, and the
  second QR code opens the page in the browser. A sign-in lasts an hour here.
- The device takes the browser's language. Units, forecast source and charts start at
  their defaults; change them later on the web settings page.
- Joining a network can move the device's own network to another channel, which may
  drop the phone for a moment.

**From the phone app**, by Bluetooth, which also brings the app's display settings.

On battery, setup is offered for 30 minutes; then a button press starts it again.

## Pairing with the phone app

The same Bluetooth protocol as the Indicator (see
[seeed_studio/indicator/README.md](../indicator/README.md)'s "Credential provisioning"), with
two differences set through `provisioning_set_options()`:

- It advertises as `PROV_E1002_xxxxxx`, which the phone apps list as
  "reTerminal E1002 (xxxxxx)".
- It has a second endpoint, `sensecap-prefs`. The app first sends its units,
  tile order, hidden tiles, forecast source and wind-arrow setting there
  (`model/prefs.h` has the format). If that fails, pairing goes on and the
  device uses the defaults.

To change a setting later, use the web settings page, or change it in the app and pair again. App versions
from before the reTerminal was supported can still pair it, with default settings.

## To check on a device

- That the charger chip reports USB power. If it doesn't, the device behaves as on battery.
- The charging current. This firmware leaves the charger's own settings alone;
  Zephyr's sets 500 mA.
- Setup from a browser: a first start with nothing saved, joining from both QR
  codes, wrong details, and phone pairing while the device's own network is on.
- The web settings page: refusing a wrong API key, changing Wi-Fi and going back after a failure, a new
  address, the user's own PIN, and the 10 minutes on battery.
- Sleep current, and waking from deep sleep by timer and by button.
- Battery life, which hasn't been measured or estimated.

## Licence

This firmware is under the [PolyForm Noncommercial License 1.0.0](../LICENSE), with
the notices in [NOTICE](../NOTICE), unlike the rest of the repo, which is MIT. You can
use, change and share it for noncommercial purposes. **Commercial use or
distribution needs a separate written agreement with David Mercer:** ask through
the [GitHub repo](https://github.com/dewmercer/SenseCAPWeather). Third-party parts
keep their own licences.

## Translations

The table all the displays share (`seeed_studio/shared/weather_core/format/i18n_strings.c`) holds the seven
languages every platform has. The reTerminal also has Simplified Chinese, in
`i18n_strings_zh.c` beside it; other platforms don't yet. Choose it on the web
settings page, or set the device up from a browser in Chinese. Pairing with a phone
gives English instead, as the apps have no Chinese.

- **Adding a string:** add it to both tables; the host tests fail if it's missing from
  the Chinese one, out of order or changes a placeholder.
- **Then run `seeed_studio/shared/epaper_app/tools/gen_fonts.py`:** the Chinese fonts only have the characters in use,
  and the tests fail if one is missing. It needs Noto Sans SC; the script says where to
  get it.
- **Not checked by a native speaker yet.**

## Credits and licences

- The panel's command sequence in `components/epaper_board/board/epd_ed2208.c` is ported from the
  [Zephyr Project](https://github.com/zephyrproject-rtos/zephyr)'s
  `display_ed2208_gca.c`, and pins and registers come from its board files:
  Apache-2.0, see [LICENSE-Apache-2.0.txt](LICENSE-Apache-2.0.txt). Its start-up
  settings follow Waveshare's `epd7in3e.py`.
- The fonts are generated from Montserrat and, for Chinese, Noto Sans SC (both SIL
  Open Font License 1.1).
- QR codes are drawn with Project Nayuki's [QR Code generator](https://www.nayuki.io/page/qr-code-generator-library)
  (MIT), copied with only trailing spaces removed into `shared/epaper_app/third_party/qrcodegen/`.
- Forecasts: National Weather Service and [Open-Meteo](https://open-meteo.com)
  (CC BY 4.0), which also supplies air quality. Both are credited on the screen.
- ESP-IDF and the software it includes: FreeRTOS and cJSON (MIT); Apache NimBLE and
  Mbed TLS (Apache-2.0); lwIP, wpa_supplicant and protobuf-c (BSD).

The About page (`ui/page_about.c`) lists the same; keep the two in step.

[THIRD_PARTY_LICENSES.txt](THIRD_PARTY_LICENSES.txt) has the full notices. The
device serves it at `/licenses.txt`, linked from the web settings page. It's
generated, so after changing what the firmware links, or ESP-IDF's version,
build and then run
`python3 scripts/licenses/make_firmware_licenses.py reterminal seeed_studio/reterminal/build`.
