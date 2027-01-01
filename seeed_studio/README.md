# SenseCAP Weather for Seeed Studio displays

Firmware that shows your SenseCAP weather station on four of
[Seeed Studio](https://www.seeedstudio.com)'s displays, using the same data as this project's
apps. It replaces the firmware the display came with. This is an independent project, not
Seeed's own firmware.

> **Not for commercial use or distribution.** Everything in this directory is free for
> noncommercial use only. Any commercial use or distribution needs a separate written
> agreement with David Mercer. See [Licence](#licence).

## What's here

| | |
|---|---|
| [`indicator/`](indicator/README.md) | Firmware for the **SenseCAP Indicator**, a 4-inch touchscreen powered over USB. Tested on the device |
| [`reterminal/`](reterminal/README.md) | Firmware for the **reTerminal E1002**, a 7.3-inch colour e-paper display with a battery. Tested on the device over USB, not yet on its battery |
| [`xiao75/`](xiao75/README.md) | Firmware for the **7.5-inch black-and-white e-paper kit** (TRMNL 7.5" OG DIY Kit). **Not yet run on the kit** |
| [`xiao29/`](xiao29/README.md) | Firmware for a **2.9-inch four-colour e-paper display** put together from Seeed's parts, powered over USB. **Not yet run on the device** |
| [`shared/`](shared/README.md) | The code they have in common, and the tests |
| [`FLASHING.md`](FLASHING.md) | How to install the firmware on any of them from a Mac, a Windows PC or a Linux computer, and how to go back to the original |
| [`LICENSE`](LICENSE) | The licence for everything in this directory, apart from third-party parts |
| [`NOTICE`](NOTICE) | The notices that must accompany every copy |

## Where to start

- **To install a finished release:** follow [FLASHING.md](FLASHING.md).
- **To set up and use a display:** see [the SenseCAP Indicator](../USING.md#the-sensecap-indicator)
  or [Using the reTerminal E1002](reterminal/USING.md). The 7.5-inch kit works like the reTerminal, with
  [these differences](xiao75/README.md#using-it). The 2.9-inch display has
  [its own instructions](xiao29/README.md#using-it).
- **To build or change the firmware:** see
  [Build it yourself](FLASHING.md#build-it-yourself), then each firmware's README for how it
  works.

You need a SenseCAP weather station that already reports to your SenseCAP account.

## Working on the code

- All of them are written in C for the ESP32-S3 processor, with ESP-IDF.
  **Only ESP-IDF 5.x is supported (5.1 or later); 6.x doesn't work.**
  Use 5.3.5, the version the devices run. The Indicator also
  needs [Seeed's board-support code](FLASHING.md#3-get-the-source), which isn't included here.
- **All of them use [`shared/weather_core/`](shared/README.md)**, for SenseCAP, Wi-Fi, saved
  settings, calculations and translations, and [`shared/device_web/`](shared/README.md#device_web),
  for the setup and settings web pages. Build every firmware after changing either.
- **The e-paper displays all run the same app**, in
  [`shared/epaper_app/`](shared/README.md). Their own directories hold only the screen
  driver, pins and build files. Build all three after changing it. Small
  screens have their own pages.
- **Each firmware is a separate ESP-IDF project** with its own settings and build directory, and needs
  only `shared/` beside it. In VS Code, open a firmware's directory, or `seeed_studio.code-workspace` for
  everything; see [Use Visual Studio Code](FLASHING.md#use-visual-studio-code).
- **To build without installing ESP-IDF,** use [Docker](FLASHING.md#use-docker):
  `bash seeed_studio/docker_build.sh`. GitHub builds them all this way for every pull request.
- The tests run on any computer with a C compiler. Most need cJSON's source, which comes with
  ESP-IDF. From the root of the repository:

  ```
  bash seeed_studio/shared/host_tests/run.sh
  ```

### Adding another display

Give it its own directory here ([an e-paper board](shared/README.md#adding-an-e-paper-board)
needs little more than a screen driver), and add it to this README and to
[FLASHING.md](FLASHING.md). The flashing guide must cover every display in this directory: the
table of differences, how it connects on each system, the commands to back up, install and
update it, its build directory, how to go back to its original firmware, and anything particular
to it under Troubleshooting. Add it to `seeed_studio.code-workspace` and
`shared/.vscode/c_cpp_properties.json` too, and give it a `.vscode/` like the others'.
Add it to `docker_build.sh` and the `firmware` job in `.github/workflows/ci.yml` as well. If it hasn't been run on the device, say so there.

## Licence

Everything here is under the [PolyForm Noncommercial License 1.0.0](LICENSE), with the notices
in [NOTICE](NOTICE). This differs from most of the repository, which is under the MIT License.

- **You can** use, change and share it for noncommercial purposes. If you share it, include
  the licence and the notices.
- **You can't** use or distribute it commercially without a separate written agreement with
  David Mercer. Ask through the [GitHub repo](https://github.com/dewmercer/SenseCAPWeather).

The LICENSE file has the full terms, and they are what counts if this summary differs.

Versions 1.0.0 to 1.3.0 of the Indicator firmware were released under the MIT License, which
still applies to those versions.

Third-party parts keep their own licences. Each firmware has different ones, so these files
stay in their directories:

- [Indicator](indicator/THIRD_PARTY_LICENSES.txt)
- [reTerminal](reterminal/THIRD_PARTY_LICENSES.txt), whose screen code is partly ported from
  the Zephyr Project under the [Apache License 2.0](reterminal/LICENSE-Apache-2.0.txt)
- [7.5-inch kit](xiao75/THIRD_PARTY_LICENSES.txt)
- [2.9-inch display](xiao29/THIRD_PARTY_LICENSES.txt)
