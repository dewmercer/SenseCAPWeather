# Flashing the Seeed Studio displays

How to install this project's firmware from a Mac, a Windows PC or a Linux computer on:

- the **SenseCAP Indicator**
- the **reTerminal E1002**
- the **7.5-inch black-and-white kit**, which Seeed sells as the TRMNL 7.5" (OG) DIY Kit.
  **The firmware hasn't been run on this kit yet**, so expect problems, and back up first.
- the **2.9-inch four-colour display**, put together from [three Seeed parts](xiao29/README.md#parts).
  **The firmware hasn't been run on this one yet either.**

There are two ways:

- **[Install a release](#install-a-release)**: download the finished firmware and copy it
  to the device. This is the one most people want.
- **[Build it yourself](#build-it-yourself)**: compile the firmware from this repository, to
  change it or try unreleased work.

Start with [Connect the device](#connect-the-device) either way. If something goes wrong,
see [Troubleshooting](#troubleshooting).

## Before you start

You need:

- The device, and a **USB-C data cable**. Some cables only charge, and those won't work.
- The [three SenseCAP details](../USING.md#finding-your-credentials) and a 2.4 GHz Wi-Fi
  network, to set the device up afterwards.

**This replaces the firmware the device came with.** [Back it up first](#3-back-up-the-original-firmware)
if you might want it back.

The devices use the same commands, with these differences:

| | SenseCAP Indicator | reTerminal E1002 | 7.5-inch kit | 2.9-inch display |
|---|---|---|---|---|
| Release files are named | `…-Indicator-…` | `…-reTerminal-E1002-…` | `…-7.5inch-kit-…` | `…-2.9inch-…` |
| Flash memory | 8 MB (`0x800000`) | 32 MB (`0x2000000`) | 16 MB (`0x1000000`) | 16 MB (`0x1000000`) |
| Connects through | A CH340 chip | A CH340 chip | The processor's own USB | The processor's own USB |
| Serial ports it shows | Two; use the CH340 one | One | One, while it's awake | One |
| Before connecting | Nothing | Turn on the power switch on the back | Switch it on | Nothing |
| Source directory | `seeed_studio/indicator/` | `seeed_studio/reterminal/` | `seeed_studio/xiao75/` | `seeed_studio/xiao29/` |
| Needs Seeed's board-support code to build | Yes | No | No | No |

## Connect the device

Plug the device into the computer:

- **Indicator:** just plug it in.
- **reTerminal:** slide the power switch on the back to **ON** first, and press the green
  button to wake it.
- **7.5-inch kit:** switch it on first, and use the USB-C port on the small XIAO board. If no
  port appears, [put it in BOOT mode](#boot-mode).
- **2.9-inch display:** use the USB-C port on the small XIAO board. If no port appears,
  [put it in BOOT mode](#boot-mode).

The computer shows the device as a serial port. Find its name, because the commands below need
it in place of `<PORT>`.

If you can't tell which port is the device's, list the ports, unplug it, and list them
again. The one that disappears is yours.

### Mac

```
ls /dev/cu.*
```

- **Indicator and reTerminal:** `/dev/cu.usbserial-…`, for example `/dev/cu.usbserial-1110`.
  With the chip maker's own driver installed it's `/dev/cu.wchusbserial…` instead.
- **7.5-inch kit and 2.9-inch display:** `/dev/cu.usbmodem…`. It needs no driver.

Current macOS versions include a driver for the CH340. Only if no port appears for an Indicator
or reTerminal, install
[WCH's Mac driver](https://www.wch-ic.com/downloads/CH34XSER_MAC_ZIP.html):

1. Unzip the download and run the installer in it.
2. Open **CH34xVCPDriver** from Applications and click **Install**.
3. If macOS blocks it, allow it in **System Settings → Privacy & Security**. Then check that
   it's on in **System Settings → General → Login Items & Extensions → Driver Extensions**.
4. Unplug the device and plug it in again.

### Windows

Open **Device Manager** and expand **Ports (COM & LPT)**. `<PORT>` is the part in brackets, such
as `COM5`, after the name:

- **Indicator and reTerminal:** **USB-SERIAL CH340 (COM*n*)**
- **7.5-inch kit and 2.9-inch display:** **USB Serial Device (COM*n*)**. Windows 10 and 11 need no driver for it.

Windows 11 usually has the CH340 driver already. If an Indicator or reTerminal is under **Other devices** with a
warning sign, or isn't listed, install
[WCH's Windows driver](https://www.wch-ic.com/downloads/CH341SER_EXE.html), then unplug the
device and plug it in again.

### Linux

```
ls /dev/ttyUSB* /dev/ttyACM*
```

- **Indicator and reTerminal:** usually `/dev/ttyUSB0`
- **7.5-inch kit and 2.9-inch display:** usually `/dev/ttyACM0`

The drivers are part of the Linux kernel, so there's nothing to install, but your account needs
permission to use serial ports:

```
sudo usermod -a -G dialout $USER     # Debian, Ubuntu, Fedora
sudo usermod -a -G uucp $USER        # Arch
```

Log out and back in for that to take effect.

### The Indicator's second port

The Indicator has two processors, and each has its own port. The firmware goes on the
ESP32-S3, which is the CH340 port described above. **Don't use the other one.** It belongs to
the RP2040, which runs the built-in sensors and keeps Seeed's firmware:

| | Use this: ESP32-S3 | Not this: RP2040 |
|---|---|---|
| Mac | `/dev/cu.usbserial-…` | `/dev/cu.usbmodem…` |
| Windows | USB-SERIAL CH340 | USB Serial Device |
| Linux | `/dev/ttyUSB0` | `/dev/ttyACM0` |

### BOOT mode

This is for the 7.5-inch kit and the 2.9-inch display. The kit disappears from USB when it sleeps, and
either may not show a port because of the firmware on it. To make the device stay connected for
flashing, use the two small buttons on the XIAO board:

1. Hold **BOOT**.
2. Press and release **RESET**.
3. Let go of **BOOT**.

The port should appear within a few seconds. Its name may have changed. After flashing, press
**RESET** if the device doesn't start by itself.

## Install a release

### 1. Install esptool

[esptool](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/) is the free program
from Espressif, the maker of the ESP32-S3, that copies firmware to it.

**Mac**, with [Homebrew](https://brew.sh):

```
brew install esptool
```

**Windows:**

1. Install [Python](https://www.python.org/downloads/) 3.10 or later.
2. Open **PowerShell** and run:

   ```
   py -m pip install esptool
   ```

3. **In every command below, type `py -m esptool` in place of `esptool`.**

**Linux**, with [pipx](https://pipx.pypa.io), which your distribution has as a package:

```
sudo apt install pipx          # Debian, Ubuntu
sudo dnf install pipx          # Fedora
sudo pacman -S python-pipx     # Arch

pipx install esptool
pipx ensurepath
```

Then open a new terminal.

**Without Python or Homebrew**, on any of them, download the program for your computer from
[esptool's releases](https://github.com/espressif/esptool/releases) and unzip it. Run it
by its path, such as `.\esptool.exe` or `./esptool`.

**Check that it works**, with the device connected:

```
esptool -p <PORT> flash-id
```

It should report an **ESP32-S3**, and a flash size of **8MB** for the Indicator, **32MB**
for the reTerminal or **16MB** for the 7.5-inch kit and the 2.9-inch display. If it does, the driver, the port and the
cable are all fine.

> These commands are for esptool 5. Version 4 calls the program `esptool.py` and uses
> underscores: `flash_id`, `read_flash`, `write_flash`, `erase_flash`.

### 2. Download the firmware

Go to the [latest release](https://github.com/dewmercer/SenseCAPWeather/releases/latest) and
download one file for your device:

| File | Use it for | Address | Settings on the device |
|---|---|---|---|
| `…-full.bin` | A first install | `0x0` | Erased |
| `…-app.bin` | Updating a device that already runs this firmware | `0x10000` | Kept |

**The file and the address go together.** With the wrong address the device won't start,
though you can fix that by flashing it again correctly.

To check the download, get `SHA256SUMS.txt` as well. In the directory with the files, run:

```
shasum -a 256 --ignore-missing -c SHA256SUMS.txt     # Mac
sha256sum --ignore-missing -c SHA256SUMS.txt         # Linux
```

On Windows, run this and compare the result with the line in `SHA256SUMS.txt`:

```
Get-FileHash <FILE>
```

### 3. Back up the original firmware

Do this before the first install. Skip it when updating.

Indicator, at least 3 minutes:

```
esptool --chip esp32s3 -p <PORT> -b 460800 read-flash 0x0 0x800000 indicator-original.bin
```

reTerminal, at least 12 minutes:

```
esptool --chip esp32s3 -p <PORT> -b 460800 read-flash 0x0 0x2000000 reterminal-original.bin
```

7.5-inch kit:

```
esptool --chip esp32s3 -p <PORT> -b 460800 read-flash 0x0 0x1000000 xiao75-original.bin
```

2.9-inch display. A new XIAO board only has Seeed's test program, so this matters only if you've put
something else on it:

```
esptool --chip esp32s3 -p <PORT> -b 460800 read-flash 0x0 0x1000000 xiao29-original.bin
```

Keep the file somewhere safe and private. If you'd already used the device, it contains your
Wi-Fi password.

### 4. Flash it

Run the command from the directory with the download, and use the version you downloaded in
place of `1.5.0`. Don't unplug the device until it finishes.

**First install**

Indicator:

```
esptool --chip esp32s3 -p <PORT> -b 460800 write-flash 0x0 SenseCAP-Weather-1.5.0-Indicator-full.bin
```

reTerminal:

```
esptool --chip esp32s3 -p <PORT> -b 460800 write-flash 0x0 SenseCAP-Weather-1.5.0-reTerminal-E1002-full.bin
```

7.5-inch kit:

```
esptool --chip esp32s3 -p <PORT> -b 460800 write-flash 0x0 SenseCAP-Weather-1.5.0-7.5inch-kit-full.bin
```

2.9-inch display, from the first release that includes it:

```
esptool --chip esp32s3 -p <PORT> -b 460800 write-flash 0x0 SenseCAP-Weather-<VERSION>-2.9inch-full.bin
```

**Update**

Indicator:

```
esptool --chip esp32s3 -p <PORT> -b 460800 write-flash 0x10000 SenseCAP-Weather-1.5.0-Indicator-app.bin
```

reTerminal:

```
esptool --chip esp32s3 -p <PORT> -b 460800 write-flash 0x10000 SenseCAP-Weather-1.5.0-reTerminal-E1002-app.bin
```

7.5-inch kit:

```
esptool --chip esp32s3 -p <PORT> -b 460800 write-flash 0x10000 SenseCAP-Weather-1.5.0-7.5inch-kit-app.bin
```

2.9-inch display:

```
esptool --chip esp32s3 -p <PORT> -b 460800 write-flash 0x10000 SenseCAP-Weather-<VERSION>-2.9inch-app.bin
```

It worked if esptool says **Hash of data verified**. The device then restarts by itself. If the
kit or the 2.9-inch display doesn't, press **RESET** on the XIAO board. The reTerminal's and the
2.9-inch display's screens flash for about 30 seconds each time they change, which is normal.

### 5. Set it up

After a first install, the device shows its setup screen. Follow:

- [The SenseCAP Indicator](../USING.md#the-sensecap-indicator)
- [Setting up the reTerminal](reterminal/USING.md#setting-it-up)
- The 7.5-inch kit: the same steps as the reTerminal, with
  [these differences](xiao75/README.md#using-it)
- [Using the 2.9-inch display](xiao29/README.md#using-it)

After an update, it carries on with the settings it had.

### Or flash from a web browser

Espressif's [web flasher](https://espressif.github.io/esptool-js/) does steps 1 and 4 without
installing esptool. It needs Chrome or Edge on a computer, and the device's port to be showing,
as in [Connect the device](#connect-the-device). It can't make a backup.

1. Under **Program**, choose a baud rate of **460800** and click **Connect**.
2. Pick the device's port from the browser's list.
3. Enter the address (`0x0` for `-full.bin`, `0x10000` for `-app.bin`) and choose the file.
   Leave the other options alone, and **Erase all** off.
4. Click **Program** and wait for it to finish.
5. Click **Disconnect**, then unplug the device and plug it in again if it hasn't restarted.

## Build it yourself

### 1. Install ESP-IDF 5.3.5

ESP-IDF is Espressif's development kit, and it includes its own esptool. **Only ESP-IDF 5.x is supported (5.1 or later); 6.x doesn't work.**
The build stops straight away on any other version.

**Use 5.3.5,** the version the devices run. 5.5.4 also builds the first three, but hasn't been tried on a
device, and other 5.x versions are untested.

It needs a few gigabytes of disk space. Its directory, and this repository's, must not have
spaces in their paths.

**Mac:** install the tools it needs:

```
xcode-select --install
brew install cmake ninja dfu-util python3
```

**Linux:** install the tools it needs.

Debian and Ubuntu:

```
sudo apt-get install git wget flex bison gperf python3 python3-pip python3-venv cmake ninja-build ccache libffi-dev libssl-dev dfu-util libusb-1.0-0
```

Arch:

```
sudo pacman -S --needed gcc git make flex bison gperf python cmake ninja ccache dfu-util libusb
```

On other distributions, install the packages with the equivalent names.

**Mac and Linux:** then download and install ESP-IDF:

```
mkdir -p ~/esp
cd ~/esp
git clone -b v5.3.5 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf
./install.sh esp32s3
```

**Windows:** download and run the
[ESP-IDF 5.3.5 offline installer](https://github.com/espressif/idf-installer/releases/tag/offline-5.3.5).
It includes everything, Python and Git too. Keep the installation path short (90 characters at
most).

### 2. Open an ESP-IDF terminal

The `idf.py` command only works in a terminal set up for it, so do this each time.

- **Mac and Linux:** run `. ~/esp/esp-idf/export.sh`
- **Windows:** open the ESP-IDF PowerShell or Command Prompt that the installer added to the
  Start menu

Check it with `idf.py --version`, which should say `v5.3.5`.

### 3. Get the source

```
git clone https://github.com/dewmercer/SenseCAPWeather.git
```

**For the Indicator only**, also download Seeed's board-support code, from the same directory so
that the two end up side by side:

```
git clone https://github.com/Seeed-Solution/SenseCAP_Indicator_ESP32.git
```

To keep it somewhere else, set the `SENSECAP_INDICATOR_BSP_DIR` environment variable to the
path of its `components` directory.

### 4. Build

Go to the device's directory in `SenseCAPWeather/seeed_studio`: `indicator`, `reterminal`,
`xiao75` for the 7.5-inch kit or `xiao29` for the 2.9-inch display. Then run:

```
idf.py set-target esp32s3
idf.py build
```

`set-target` is only needed the first time. The first build takes several minutes, and later
ones are much quicker.

**The version** is in menuconfig, under **Application manager → Project version**. Each firmware's
`sdkconfig.defaults` has the default. A project you've already built keeps the version it had, and
the build warns you if that differs from the default.

To build in Visual Studio Code instead, see [Use Visual Studio Code](#use-visual-studio-code).

### 5. Flash

If the device still has its original firmware, first
[back it up](#3-back-up-the-original-firmware). ESP-IDF's esptool is version 4, so in this
terminal the Indicator's backup command is:

```
python -m esptool --chip esp32s3 -p <PORT> -b 460800 read_flash 0x0 0x800000 indicator-original.bin
```

For the reTerminal, use `0x2000000` and `reterminal-original.bin`. For the 7.5-inch kit, use
`0x1000000` and `xiao75-original.bin`, and for the 2.9-inch display `0x1000000` and
`xiao29-original.bin`.

Then, **for a first install**, erase the device and flash it:

```
idf.py -p <PORT> erase-flash flash monitor
```

**After that**, leave out `erase-flash` to keep the device's settings:

```
idf.py -p <PORT> flash monitor
```

`monitor` shows the device's log once it restarts. Press **Ctrl+]** to leave it. Then
[set the device up](#5-set-it-up).

### Use Docker

With [Docker](https://docs.docker.com/get-started/get-docker/) you can build without installing
ESP-IDF. [Get the source](#3-get-the-source), then, from the root of this repository:

```
bash seeed_studio/docker_build.sh reterminal
```

Use `indicator`, `reterminal`, `xiao75` or `xiao29`, or leave the name out to build them all. The first time,
it downloads Espressif's image of ESP-IDF 5.3.5, which takes several gigabytes. On Windows, run it
in WSL.

The result is in the firmware's `build-docker` directory. The script always uses the settings in
`sdkconfig.defaults`, and doesn't touch a build you've made any other way. It doesn't flash: Docker
on a Mac or Windows PC can't normally reach USB devices. To flash, install
[esptool](#1-install-esptool), then run this from `build-docker`:

```
python -m esptool --chip esp32s3 -p <PORT> write_flash @flash_args
```

### Use Visual Studio Code

Each firmware is an ESP-IDF project of its own, and works with Espressif's
[ESP-IDF extension](https://marketplace.visualstudio.com/items?itemName=espressif.esp-idf-extension).
VS Code offers to install it, and Microsoft's C/C++ extension, when you open a project. The
commands below are in the Command Palette (**View → Command Palette**).

1. [Get the source](#3-get-the-source).
2. Open one of these:
   - **One firmware:** **File → Open Folder**, then `seeed_studio/indicator`, `seeed_studio/reterminal`,
     `seeed_studio/xiao75` or `seeed_studio/xiao29`.
   - **All of them and the code they share:** **File → Open Workspace from File**, then
     `seeed_studio/seeed_studio.code-workspace`. Choose the one to build with **ESP-IDF: Pick a
     Workspace Folder**.
3. Choose ESP-IDF 5.3.5 with **ESP-IDF: Select Current ESP-IDF Version**, once for each firmware. Only
   5.x is supported: the build refuses 6.0 and later. If 5.3.5 isn't listed, install it with **ESP-IDF: Open ESP-IDF
   Installation Manager**. The extension doesn't list copies of ESP-IDF installed any other way.
4. Run **ESP-IDF: Build Your Project**. You don't need to set the target.
5. To flash, run **ESP-IDF: Select Port to Use**, then **ESP-IDF: Build, Flash and Start a Monitor on
   Your Device**. If it asks how to flash, choose **UART**. Back up the original firmware first.

- **Code completion works after the first build,** which writes the list of files and settings it
  needs. In the shared code, choose which firmware's settings to use at the right of the status bar.
- **If CMake Tools asks you to choose a kit,** ignore it: the ESP-IDF extension does the building.
  The workspace file stops it asking.
- **If Seeed's board-support code isn't beside this repository,** set `SENSECAP_INDICATOR_BSP_DIR`
  in the extension's `idf.customExtraVars` setting. VS Code may not see variables set in a terminal.
- **Your choices stay on your computer.** The extension saves the ESP-IDF version and port in
  `.vscode/settings.json`, which Git ignores.

## Going back to the original firmware

Write your backup to address `0x0`. This erases this project's settings too. For the Indicator:

```
esptool --chip esp32s3 -p <PORT> -b 460800 write-flash 0x0 indicator-original.bin
```

For the others, use `reterminal-original.bin`, `xiao75-original.bin` or `xiao29-original.bin`.

Without a backup, you can download the original firmware:

- **Indicator:** the ESP32-S3 file in
  [Seeed's release](https://github.com/Seeed-Solution/SenseCAP_Indicator_ESP32/releases/tag/v1.0.0),
  with [Seeed's instructions](https://wiki.seeedstudio.com/SenseCAP_Indicator_How_To_Flash_The_Default_Firmware/).
  Ignore the RP2040 parts, because this project doesn't change that processor.
- **reTerminal:** Seeed's
  [web firmware page](https://seeed-projects.github.io/OSHW-reTerminal-Series-E-D/), or the
  firmware flasher described in
  [Seeed's guide](https://wiki.seeedstudio.com/getting_started_with_reterminal_e1002/).
- **7.5-inch kit:** [TRMNL's flash page](https://trmnl.com/flash), in Chrome or Edge. Choose
  Seeed's OG DIY Kit as the device. To connect a kit running this project's firmware, use
  [BOOT mode](#boot-mode) rather than the button steps on that page.
- **2.9-inch display:** there's nothing to go back to unless you made a backup. The XIAO is a
  general-purpose board, so you can put any other program for it on instead.

## Erasing a device

Before giving a device away, erase it. This removes your Wi-Fi password and SenseCAP details,
and the firmware too:

```
esptool --chip esp32s3 -p <PORT> erase-flash
```

## Troubleshooting

**No serial port appears.**
Try another cable first, since charge-only ones are common, then a USB port on the computer
itself rather than a hub. On the reTerminal and the 7.5-inch kit, check the power switch. On the kit and the 2.9-inch display, use
[BOOT mode](#boot-mode). On the others, check the driver under
[Connect the device](#connect-the-device).

**On Linux, the port appears and then vanishes.**
This affects the Indicator and reTerminal. `brltty`, a program for braille displays, can mistake the
CH340 for one. Ubuntu 22.04 is known
to do this. If you don't use a braille display, remove it with `sudo apt remove brltty`, then
plug the device in again.

**"Permission denied" on Linux.**
Your account isn't in the serial port group yet. See [Linux](#linux), and remember to log out
and back in.

**"Port is busy", "Access is denied" or "Could not open port".**
Another program is using the port. Close any serial monitor, Arduino IDE or web flasher tab.
Also check the port's name, which can change when you plug the device in again.

**"Failed to connect" or "No serial data received".**
- On the Indicator, make sure it's the CH340 port and not the RP2040's.
- On the reTerminal, press the green button to wake it, then run the command straight away.
- On the 7.5-inch kit and the 2.9-inch display, use [BOOT mode](#boot-mode).
- Unplug the device, plug it in again and retry.

**It stops partway, or reports an invalid packet.**
Use a slower speed by changing `-b 460800` to `-b 115200`. Backing up the reTerminal then takes
about 50 minutes. The speed setting makes no difference on the 7.5-inch kit or the 2.9-inch display. A shorter or better
cable can also help.

**"esptool: command not found", or Windows doesn't recognise it.**
On Windows, use `py -m esptool`. On Linux, run `pipx ensurepath` and open a new terminal.

**The device doesn't start after flashing.**
Check that the file and address match: `-full.bin` at `0x0`, `-app.bin` at `0x10000`. The app
file alone isn't enough for a first install. When in doubt, flash `-full.bin` at `0x0`, which
also erases the settings.

**The 2.9-inch display's screen stays blank or never changes.**
Check that the screen's ribbon cable is fully in and its latch closed, and that the parts are
[the right ones](xiao29/README.md#parts): a similar Seeed board is wired differently.

**"idf.py: command not found".**
This terminal isn't set up. See [Open an ESP-IDF terminal](#2-open-an-esp-idf-terminal).

**ESP-IDF's `export.sh` complains about the Python environment.**
Your Python was probably upgraded since ESP-IDF was installed. Run `./install.sh esp32s3` in
`~/esp/esp-idf` again.

**The Indicator build can't find `bsp`.**
Seeed's board-support code isn't beside this repository. See [Get the source](#3-get-the-source).
