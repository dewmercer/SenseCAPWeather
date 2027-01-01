#!/usr/bin/env python3
# scripts/licenses/make_firmware_licenses.py
# Purpose:
#   Writes seeed_studio/<firmware>/THIRD_PARTY_LICENSES.txt: the licences and copyright notices of
#   the third-party software linked into the Indicator, reTerminal or 7.5-inch kit firmware, after
#   the firmware's own LICENSE and NOTICE, which they share.
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT
"""Usage, from the repo root, after building the firmware:

    python3 scripts/licenses/make_firmware_licenses.py indicator|reterminal|xiao75|xiao29 BUILD_DIRECTORY

Run it again after changing ESP-IDF's version or anything the firmware links.
It stops if a linked library isn't accounted for below. Notices found only in
source files are collected from the files that were linked, going by the
build's map file and compile_commands.json. ESP-IDF comes from IDF_PATH
(default ~/esp/esp-idf), and Seeed's board support from
SENSECAP_INDICATOR_BSP_DIR (default: cloned beside this repo).
"""

import json
import os
import pathlib
import re
import sys

# This repo's root, ESP-IDF's components, and Seeed's.
REPO = pathlib.Path(__file__).resolve().parents[2]
IDF = pathlib.Path(os.environ.get("IDF_PATH", pathlib.Path.home() / "esp/esp-idf"))
SEEED = pathlib.Path(os.environ.get("SENSECAP_INDICATOR_BSP_DIR", REPO.parent / "SenseCAP_Indicator_ESP32/components"))
# Licence texts that neither of those includes, from each project itself.
TEXTS = pathlib.Path(__file__).resolve().parent / "texts"
# Lowest address that is linked into the firmware; the map file lists dropped sections at 0.
FIRST_ADDRESS = 0x3C000000

# Pieces under the Apache License 2.0: (name, libraries it accounts for, which firmware or None for both).
APACHE = [
    ("ESP-IDF, including its Wi-Fi, Bluetooth and radio libraries. Copyright Espressif Systems (Shanghai) CO LTD",
     """app_update bootloader_support bt btbb btdm_app coexist core cxx driver efuse esp-tls esp_adc esp_app_format esp_coex
     esp_common esp_driver_gpio esp_driver_i2c esp_driver_ledc esp_driver_spi esp_driver_uart esp_driver_usb_serial_jtag
     esp_event esp_http_client esp_http_server esp_https_server esp_hw_support esp_lcd esp_mm esp_netif esp_partition
     esp_phy esp_pm esp_psram esp_ringbuf esp_rom esp_system esp_timer esp_vfs_console esp_wifi hal heap log mesh net80211
     nvs_flash nvs_sec_provider phy pp protocomm pthread soc spi_flash tcp_transport vfs wifi_provisioning""", None),
    ("Mbed TLS. Copyright The Mbed TLS Contributors", "mbedtls mbedcrypto mbedx509", None),
    ("SenseCAP Indicator board support. Copyright Seeed Technology and Espressif Systems (Shanghai) CO LTD",
     "bsp bus i2c_devices iot_button", "indicator"),
    ("The Zephyr Project's ED2208 display driver, from which the screen's command sequence is ported, and changed. "
     "Copyright Zephyr Project contributors", "", "reterminal"),
]

# Pieces with their own text: (name, licence file, libraries it accounts for, which firmware or None for both).
OWN = [
    ("FreeRTOS. Copyright (C) Amazon.com, Inc. or its affiliates", IDF / "components/freertos/FreeRTOS-Kernel/LICENSE.md", "freertos", None),
    ("lwIP", IDF / "components/lwip/lwip/COPYING", "lwip", None),
    ("wpa_supplicant", TEXTS / "wpa_supplicant.txt", "wpa_supplicant", None),
    ("TinyCrypt and micro-ecc", IDF / "components/bt/host/nimble/nimble/ext/tinycrypt/LICENSE", "", None),
    ("cJSON", IDF / "components/json/cJSON/LICENSE", "json", None),
    ("protobuf-c", IDF / "components/protobuf-c/protobuf-c/LICENSE", "protobuf-c", None),
    ("HTTP Parser", IDF / "components/http_parser/LICENSE.txt", "http_parser", None),
    ("TLSF memory allocator", TEXTS / "tlsf.txt", "", None),
    ("LVGL", SEEED / "lvgl/LICENCE.txt", "lvgl", "indicator"),
    ("Screen settings from Waveshare's e-Paper library", TEXTS / "waveshare.txt", "", "reterminal"),
    ("The screen driver's command sequence, from Waveshare's e-Paper library", TEXTS / "waveshare.txt", "", "xiao75"),
    ("The screen driver's command sequence, from Adafruit's EPD library", TEXTS / "adafruit_epd.txt", "", "xiao29"),
    ("QR Code generator library", TEXTS / "qrcodegen.txt", "", "reterminal"),
    ("Montserrat, the font", TEXTS / "montserrat.txt", "", None),
    ("Noto Sans SC, the font for Chinese", TEXTS / "notosanssc.txt", "", "reterminal"),
    ("Newlib, the C library", IDF / "components/newlib/COPYING.NEWLIB", "c m newlib", None),
]

# Holds each firmware's source directory, and the LICENSE and NOTICE they share.
FIRMWARE = REPO / "seeed_studio"
# What each firmware's file calls its device.
NAMES = {"indicator": "SenseCAP Indicator", "reterminal": "reTerminal E1002", "xiao75": "7.5-inch black-and-white kit",
         "xiao29": "2.9-inch four-colour display"}

# Libraries needing no text here: this project's own code, GCC's runtime (whose
# exception allows this use), and Tensilica's, whose notice is in SOURCE_NOTICES.
NO_TEXT = "main weather_core device_web epaper_app gcc stdc++ xt_hal xtensa"


def linked(build):
    """Finds what was linked.

    Args:
        build: the firmware's build directory, a Path.
    Returns:
        A set of (library, object), such as ("lwip", "tcp.c.obj").
    Raises:
        SystemExit: if there's no map file.
    """
    maps = list(build.glob("*.map"))
    if not maps:
        sys.exit(f"no map file in {build}: build the firmware first")
    text = maps[0].read_text(errors="replace").split("Linker script and memory map", 1)[1]
    found = re.findall(r"0x([0-9a-f]{8,}) +0x([0-9a-f]+) \S*?lib([\w+-]+)\.a\(([^)]+)\)", text)
    return {(library, obj) for address, size, library, obj in found if int(address, 16) >= FIRST_ADDRESS and int(size, 16)}


def source_notices(build, objects):
    """Collects the notices that linked source files, and the headers beside them, carry themselves.

    Args:
        build: as for linked(). objects: linked()'s result.
    Returns:
        A list of (notice text, sorted file names), without repeats.
    """
    notices = {}
    files = set()
    for command in json.loads((build / "compile_commands.json").read_text()):
        path = pathlib.Path(command["file"])
        library = re.search(r"__idf_([\w-]+)\.dir", command.get("output", "") + command["command"])
        # The libraries of Mbed TLS aren't __idf_ targets; its files carry only Apache notices.
        if library and (library[1], path.name + ".obj") in objects and REPO not in path.parents:
            files.add(path)
    # Headers whose code ends up in the firmware, named by NimBLE's licence and ESP-IDF's copyright page.
    files.add(IDF / "components/bt/porting/nimble/include/os/queue.h")
    files.add(IDF / "components/xtensa/include/xtensa/xtruntime.h")
    for path in sorted(files):
        if not path.exists():
            path = IDF / "components/bt/host/nimble/nimble/porting/nimble/include/os" / path.name
        text = path.read_text(errors="replace")
        comments = re.findall(r"/\*.*?\*/|(?:^[ \t]*//[^\n]*\n)+", text, re.S | re.M)
        for comment in comments:
            if not re.search(r"copyright", comment, re.I) or not re.search(r"Redistribution|Permission|provided that|derived from this", comment):
                continue
            lines = [re.sub(r"^\s*(?:/\*+|\*+/|\*+|//+)?[ \t]?", "", line).replace("*/", "").rstrip() for line in comment.split("\n")]
            body = "\n".join(lines).strip()
            # Everything from the copyright line on; before it is what the file does.
            start = re.search(r"^.*copyright", body, re.I | re.M).start()
            body = re.split(r"\n\s*(?=This file is part of)", body[start:])[0].strip()
            key = re.sub(r"\W+", " ", body).lower()
            notices.setdefault(key, (body, set()))[1].add(path.name)
    return [(body, sorted(names)) for body, names in sorted(notices.values(), key=lambda n: sorted(n[1])[0].lower())]


def main():
    """Writes the file. Takes the firmware and its build directory from the command line.

    Returns:
        None.
    Raises:
        SystemExit: for wrong arguments, a missing build, or a library nothing accounts for.
    """
    if len(sys.argv) != 3 or sys.argv[1] not in ("indicator", "reterminal", "xiao75", "xiao29"):
        sys.exit(__doc__)
    firmware, build = sys.argv[1], pathlib.Path(sys.argv[2])
    objects = linked(build)
    apache = [entry for entry in APACHE if entry[2] in (None, firmware)]
    # Every e-paper firmware is built from seeed_studio/shared/epaper_app/, so the XIAO ones share the reTerminal's
    # entries, except those about the reTerminal's own screen.
    shared = [entry for entry in OWN if firmware in ("xiao75", "xiao29") and entry[3] == "reterminal" and "Screen settings" not in entry[0]]
    own = [entry for entry in OWN if entry[3] in (None, firmware) or entry in shared]
    known = set(NO_TEXT.split())
    for entry in apache:
        known.update(entry[1].split())
    for entry in own:
        known.update(entry[2].split())
    missing = {library for library, _ in objects} - known
    if missing:
        sys.exit("add these linked libraries to this script: " + ", ".join(sorted(missing)))

    rule = "=" * 78
    parts = [f"SenseCAP Weather for the {NAMES[firmware]}: licences\n\n"
             "This firmware is under the PolyForm Noncommercial License 1.0.0, which doesn't\n"
             "allow commercial use, and includes the third-party software below, under its own\n"
             "licences. Source code, and contact for a commercial licence:\n"
             "https://github.com/dewmercer/SenseCAPWeather\n",
             "SenseCAP Weather\n\n" + (FIRMWARE / "NOTICE").read_text().strip() + "\n\n"
             + (FIRMWARE / "LICENSE").read_text().strip() + "\n"]
    names = "\n".join("- " + entry[0] for entry in apache) + "\n- Apache Mynewt NimBLE, with this notice:\n\n"
    notice = (IDF / "components/bt/host/nimble/nimble/NOTICE").read_text().strip()
    parts.append("Under the Apache License 2.0, whose text follows:\n\n" + names + notice + "\n\n" + (IDF / "LICENSE").read_text().strip() + "\n")
    parts += [f"{name}\n\n{path.read_text(errors='replace').strip()}\n" for name, path, _, _ in own]
    if firmware == "indicator":
        parts.append("Font Awesome 5 Free, the icons in LVGL's fonts\n\nCopyright Fonticons, Inc. (https://fontawesome.com). The font is under the SIL Open\n"
                     "Font License 1.1, whose text is under Montserrat above, and the icons under\n"
                     "CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/).\n")
    found = source_notices(build, objects)
    parts.append("Notices from individual source files\n\n"
                 + f"\n\n{'-' * 78}\n".join(f"{', '.join(files)}:\n\n{body}" for body, files in found) + "\n")
    text = f"\n{rule}\n".join(parts)
    output = FIRMWARE / firmware / "THIRD_PARTY_LICENSES.txt"
    output.write_text("\n".join(line.expandtabs().rstrip() for line in text.replace("\f", "").split("\n")).rstrip("\n") + "\n")
    print(f"{output.relative_to(REPO)}: {output.stat().st_size} bytes, {len(found)} notices from source files")


if __name__ == "__main__":
    main()
