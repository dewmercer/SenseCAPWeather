# Shared code for the displays

Code that more than one display's firmware uses, as three ESP-IDF components, and the tests for
them. Each firmware compiles them from here.

| | Used by | Holds |
|---|---|---|
| [`weather_core/`](weather_core) | Every display | SenseCAP, air quality, Wi-Fi, the clock, Bluetooth pairing, saved settings, calculations and translations |
| [`device_web/`](device_web) | Every display | The web pages for setup and settings, their server, and the display's own Wi-Fi network for setup |
| [`epaper_app/`](epaper_app) | The e-paper displays | The whole e-paper app: its loop, updates, setup screen, pages, buttons, battery and sleep |
| [`host_tests/`](host_tests) | | The tests, which run on any computer with a C compiler |
| `esp_idf_version.cmake` | Every display | Stops the build on a version of ESP-IDF that's too old or too new |
| `version_check.cmake` | Every display | Warns when the version being built isn't the one in `sdkconfig.defaults` |
| `epaper_project.cmake` | The e-paper displays | The build settings they share |

## What may use what

```
indicator/main  ──────────────────┐
                                  ▼
reterminal/main ──▶ epaper_app ──▶ device_web ──▶ weather_core ──▶ ESP-IDF
xiao75/main     ──▶
xiao29/main     ──▶
```

- Code only uses what's to its right. `weather_core` knows nothing about any screen,
  `device_web` nothing about what a display's own settings are, and `epaper_app` nothing about
  a particular board.
- **There are no board `#if`s.** Each e-paper firmware describes its board in a `board_t`
  (`epaper_app/board/board.h`), which holds its pins, its screen driver and sensor as
  functions, and a `board_profile_t` (`epaper_app/model/board_profile.h`) with the few things
  the pages say or show differently. Its `main.c` passes that to `epaper_app_run()`.
- `I18N_CHINESE` is the one build option. It adds the Simplified Chinese table, which only the
  e-paper displays have the fonts for.

**After changing `weather_core` or `device_web`, build every firmware. After changing `epaper_app`, build
the reTerminal, the 7.5-inch kit and the 2.9-inch display.**

## weather_core

| Path | Contents |
|---|---|
| `format/` | Calculations and text: units, trends, sun and moon, records, wind, translations. No ESP-IDF calls beyond a few types |
| `net/http` | One HTTPS request, with its reply in PSRAM. Every service's client uses it |
| `net/sensecap_client`, `net/air_quality_client` | SenseCAP and Open-Meteo |
| `net/station` | What every display asks SenseCAP for: the readings, with retries, and the position and time zone |
| `net/wifi`, `net/retry` | Joining Wi-Fi and staying joined, and trying a network before saving it. `wifi_options_t` sets what differs: a battery display keeps retrying quickly within its 20 seconds, and the Indicator backs off |
| `net/time_sync` | Setting the clock |
| `net/provisioning` | Bluetooth pairing with the phone apps |
| `net/history_cache` | The last 24 hours of each measurement, in PSRAM |
| `storage/` | Saved settings. `nvs_util` reads and writes one value, and the stores are built on it |

The names and types of saved settings must not change, or devices lose them in an update.
`host_tests/test_storage.c` checks them.

## device_web

| Path | Contents |
|---|---|
| `net/web_server` | The HTTP and HTTPS servers, signing in with the PIN, and the forms every display has: language, PIN, Wi-Fi and station |
| `net/web_setup` | Setting up from a browser: turns on the network and page, tries what was entered, saves it |
| `net/setup_network`, `net/wifi_scan`, `net/station_check`, `net/certificate` | The display's own network, nearby networks, checking a station with SenseCAP, the HTTPS certificate |
| `model/` | Reading forms, the units' form fields, and the DNS answers that bring phones to the setup page |
| `ui/html`, `ui/web_page` | Building the pages |
| `storage/web_access` | The PIN and the setup network's password |

Each firmware passes `web_server_init()` a `web_app_t`, whose functions write and save its own
settings and anything more its setup page asks for: `epaper_app/web.c` and
`indicator/main/web.c`. Settings are saved on the server's task, and the firmware's own task
then acts on `web_server_take_changes()`.

## epaper_app

| Path | Contents |
|---|---|
| `app.c` | The loop: buttons, updates, redraws, settings, sleep |
| `setup.c` | The setup screen: setting up from a browser and Bluetooth pairing, both on at once |
| `web.c` | What `device_web` needs from this app |
| `update.c` | One update: everything the pages show, into the snapshot |
| `board/` | `board_t`, and the buttons, battery and sleep, which work the same on each board |
| `net/` | Forecast and NWS alerts |
| `model/` | The snapshot, schedule, tile order, chart choice, page order, pairing settings, reading the settings form |
| `format/` | Forecast and alert parsing |
| `ui/`, `fonts/` | The pages, drawn into a buffer of 4 bits per pixel; `small_pages.c` has the ones for a small screen, and `settings_html.c` writes the web page's settings |
| `storage/settings.c` | Saves the settings from pairing and the web page |
| `tools/gen_fonts.py` | Generates the fonts |

The pages read only `snapshot_t`, which stays in RTC memory during deep sleep. Change
`SNAPSHOT_MAGIC` whenever its layout changes. Large web responses and parsed JSON go in PSRAM:
the hourly NWS forecast alone is about 160 KB.

## Tests

From the root of the repository:

```
bash seeed_studio/shared/host_tests/run.sh [DIRECTORY]
```

With `DIRECTORY`, every page is also saved there as a PNG (needs Pillow), and the web page as
HTML, with the 7.5-inch kit's in `DIRECTORY/xiao75` and the
2.9-inch display's in `DIRECTORY/xiao29`. All but the first two tests need cJSON's source, from ESP-IDF or
`libcjson-dev`. Set `SKIP_WITHOUT_CJSON=1` to leave them out when it's missing.

| Test | Covers |
|---|---|
| `test_format.c` | `weather_core/format/`, with and without Chinese |
| `test_wifi.c` | Joining, dropping, refusing and changing networks |
| `test_storage.c` | Saved settings, including their names and types in flash, and the Indicator's web settings form |
| `test_network.c` | The services' requests, replies and failures, and the clock |
| `test_model.c` | `epaper_app/model/` and `format/`, for every board, and `device_web`'s forms and pages |
| `preview.c` | Draws every page for every board |

The Wi-Fi, storage and network tests run the real code against `fake/`, a small imitation of
ESP-IDF with a clock that jumps ahead instead of waiting. It can't show that ESP-IDF itself
behaves as imitated, so changes to Wi-Fi still need trying on a device.

## Adding an e-paper board

1. Copy `xiao75/`, and change its `sdkconfig.defaults` and `partitions.csv` for the board.
2. Write its screen driver in `main/board/`, and put its pins in `board_pins.h`.
3. Describe it in `main.c` (`board_t`) and `profile.c` (`board_profile_t`).
4. Add its profile to `host_tests/test_model.c` and `host_tests/preview.c`.
5. Follow [Adding another display](../README.md#adding-another-display).

`board_profile_t` gives the screen's size and number of inks. An 800×480 screen gets the full
pages. Anything narrower gets the ones in `ui/small_pages.c`, which are laid out for 296×128.
An ink the panel doesn't have prints as the nearest it does (`gfx_ink_shown()`).
