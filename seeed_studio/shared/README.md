# Shared display code

The code that the displays in [`seeed_studio/`](../README.md) have in common. Each directory
is an ESP-IDF component: a static library that a firmware's build compiles and links in.

| Library | Used by | Contents |
|---|---|---|
| `weather_core/` | Indicator, reTerminal, 7.5-inch kit | `net/`: Wi-Fi, web requests, the clock, the SenseCAP and Open-Meteo clients, history, Bluetooth pairing. `storage/`: saved settings. `format/`: units, weather sums, station health, translations |
| `epaper_app/` | reTerminal, 7.5-inch kit | The whole application but the board: updates, pages, buttons, deep sleep, forecast, NWS alerts, the web settings page and setup network |

`esp_idf_version.cmake` is the check each firmware makes that ESP-IDF is a supported version.

What only one display has stays in its own directory:

- `indicator/main/`: its LVGL screens, touch, backlight and onboard sensor.
- `reterminal/components/epaper_board/` and `xiao75/components/epaper_board/`: the panel
  driver, pins and settings.

## Changing it

**Build every firmware that uses the library you changed**, and run its tests from the root of
the repository. They need only a C compiler, and the second also needs cJSON's source, which
comes with ESP-IDF.

```
bash seeed_studio/shared/weather_core/host_tests/run.sh
bash seeed_studio/shared/epaper_app/host_tests/run.sh [DIRECTORY]
```

The second runs everything for both e-paper boards and draws every page. With `DIRECTORY`, it
saves them there as PNGs (needs Pillow), the kit's in `DIRECTORY/xiao75`.

- **`weather_core` draws nothing**, and knows nothing of LVGL or e-paper. For example,
  `format/measurement.h` says which icon a measurement has, and each display picks its own
  symbol for it.
- **Some similar code is separate on purpose.** The displays order tiles, round values and
  total rain differently, so those aren't shared.
- **Keep the names under which settings are saved** (the NVS namespaces and keys), or an update
  loses people's settings. Both e-paper displays use the namespace `reterminal`.
- Simplified Chinese is built only when `I18N_CHINESE` is defined, which both e-paper projects
  do for every component. The Indicator has no font for it.

## Adding another e-paper board

`epaper_app` finds the board through a component called `epaper_board`, which each firmware has
in its own `components/`. It provides:

| File | What it's for |
|---|---|
| `board/board_config.h` | What the board has (colour, Always On), its names, and text that differs. Plain C, as the host tests use it |
| `board/board_pins.h` | The pins, including those that `epaper_app/board/board.h` lists |
| `board/board.c` | The functions in `epaper_app/board/board.h`: start-up, whether power is connected, and the room's temperature |
| The panel driver | `epd_show()` from `epaper_app/board/epd.h` |
| `CMakeLists.txt` | Also embeds the firmware's `THIRD_PARTY_LICENSES.txt`, which the web settings page shows |

`main/main.c` only calls `epaper_app_run()`. The firmware's top-level `CMakeLists.txt` lists
both libraries and defines `I18N_CHINESE`. Add the board to `epaper_app/host_tests/run.sh`, and
follow [Adding another display](../README.md#adding-another-display).
