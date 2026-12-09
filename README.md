# <img src="docs/images/logo.png" width="40" height="40" align="left" style="margin-right: 15px;"> NUTshell

[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](https://www.gnu.org/licenses/gpl-3.0)

**NUTshell turns a USB UPS into a network UPS, with a status display on the front.** It is a firmware
for ESP32-S3 boards: the board reads the UPS over USB and serves it on the LAN with the standard
[Network UPS Tools](https://networkupstools.org/) protocol (TCP 3493), so Home Assistant, `upsmon`,
Synology, TrueNAS and any other NUT client can watch the UPS and shut down in time, without a
Raspberry Pi or a PC running all day. An optional 128×64 OLED panel shows the state of the UPS at a
glance.

<p align="center">
  <img src="docs/images/oled/main.png" width="384" alt="Main screen: on line, 100 %, runtime, voltage, power curve of the last hour">
  <img src="docs/images/oled/battery.png" width="384" alt="On battery: runtime countdown, charge, power and time on battery">
</p>

NUTshell started as a fork of [esp32-nut](https://github.com/maverick1982/esp32-nut) by maverick1982
and is now developed on its own; see [Origins and credits](#origins-and-credits).

**Contents**: [Features](#features) · [Status display](#status-display) · [Hardware](#hardware) ·
[Supported UPS units](#supported-ups-units) · [Install](#install) · [First steps](#first-steps) ·
[NUT clients](#nut-clients) · [Development](#development) · [Documentation](#documentation) ·
[Origins and credits](#origins-and-credits) · [License](#license)

## Features

- **NUT server on the board**: the standard NUT protocol for up to 8 clients at once (`upsc`,
  `upsmon`, Home Assistant, PeaNUT, …), with `ERR DATA-STALE` when the UPS stops answering, as NUT
  does.
- **USB HID UPS units** of many brands (Eaton, APC, CyberPower, Powercom, Vertiv, …) with the
  official NUT mappings, and Megatec/Q1 units that NUT drives with `nutdrv_qx`.
- **UPS commands and settings**: battery tests, beeper, load and shutdown commands, and writable
  UPS parameters, from the Web UI or with `upscmd` and `upsrw`.
- **Automatic shutdown**: the board can send `shutdown.default` to the UPS on low battery by itself,
  for loads without a NUT client.
- **OLED status display** (optional): main and on-battery screens, network, NUT and system pages,
  night clock, and a few screens for fun. See [Status display](#status-display).
- **Web UI** with login, captive portal for the Wi-Fi setup, system log, remote syslog, NTP time,
  USB diagnostics export, and firmware updates over the air (OTA).
- **Self-recovery**: when the UPS stops answering, the board resets the USB interface, then cycles
  the USB port power, then restarts.
- **Wired network** (optional): a W5500 Ethernet module on the ESP32-S3, or an ESP32-P4 board with
  Ethernet.

| UPS telemetry | NUT server |
| :---: | :---: |
| [![UPS telemetry](docs/images/ui-ups.png)](docs/images/ui-ups.png) | [![NUT server](docs/images/ui-nut.png)](docs/images/ui-nut.png) |

More screenshots: [Web UI and settings](docs/user/web-ui.md#screenshots).

## Status display

A 128×64 SSD1306 or SSD1309 OLED panel on two GPIOs shows the UPS state without opening a browser.
The board's **BOOT** button pages through the screens; a 2 s press starts the night mode. Alerts
(on battery, low battery, stale data) always take over the screen.

| Main | Network | NUT | System |
| :---: | :---: | :---: | :---: |
| ![Main](docs/images/oled/main.png) | ![Network](docs/images/oled/network.png) | ![NUT](docs/images/oled/nut.png) | ![System](docs/images/oled/system.png) |
| **VU meter** | **Energy flow** | **NUT terminal** | **Game of Life** |
| ![VU meter](docs/images/oled/vu.png) | ![Energy flow](docs/images/oled/flow.png) | ![NUT terminal](docs/images/oled/terminal.png) | ![Game of Life](docs/images/oled/life.png) |

- **Main**: status, charge, runtime, output voltage, load, live power and the power curve of the
  last hour.
- **Network, NUT, System**: link, signal and address; NUT clients and request rate; firmware
  version, uptime, chip temperature and memory.
- **VU meter, Energy flow, NUT terminal, Game of Life**: the live power on a needle gauge, the
  power path from the wall to the load, the last NUT requests (passwords hidden), and a Game of Life
  that gets more gliders as the load grows.

The display is off by default and is set up in the **Display** tab: pins, brightness, rotation,
pixel shift against burn-in, auto-off, night schedule and one switch per screen. Parts, wiring
diagram and troubleshooting: [OLED status display: hardware, wiring and use](docs/fork/oled-display-assembly.md).

## Hardware

The reference build, in use with an Eaton Ellipse ECO 650:

| Part | Notes |
|---|---|
| ESP32-S3 DevKit with two USB-C ports (N16R8) | The `USB-OTG` pads on the back must be bridged so that the `USB` port powers the UPS |
| USB-C OTG adapter or USB-A (female) to USB-C cable | Plugs the UPS cable into the `USB` port |
| 5 V USB charger | On the `COM` port, ideally on a UPS-backed outlet |
| 2.42" SSD1309 OLED module (optional) | 4 wires: GND, 3V3, GPIO 9, GPIO 8 |

The ESP32-S3 (or ESP32-P4) is required: these chips have a USB OTG host. A plain ESP32 or an
ESP32-C3 does not work. The exact parts, the soldering and a step-by-step setup are in
[Reference hardware](docs/fork/hardware.md) and the [Setup guide](docs/fork/setup.md). Other
boards (Arduino Nano ESP32, ESP32-P4 with Ethernet, W5500 modules) and the 3D printed case:
[Boards and wiring](docs/user/boards.md).

## Supported UPS units

NUTshell follows the NUT drivers and tables (`usbhid-ups` subdrivers for Eaton/MGE, APC,
CyberPower, Powercom, Belkin/Liebert/Vertiv, Legrand, EcoFlow and others, and the `nutdrv_qx`
protocols for Megatec/Q1 units). A UPS of an unknown brand falls back to a generic HID driver.
The tested models and the known quirks are listed in [Supported UPS units](docs/user/supported-ups.md).

UPS units with a USB-to-serial adapter or a proprietary protocol are not supported yet.

## Install

Released images are on the [releases page](https://github.com/chatelp/nutshell/releases), one zip
per board. The quickest first install is the [web installer](https://chatelp.github.io/nutshell/)
(Chrome or Edge): connect the board's `COM` port and click Install. Later updates go through the
**Firmware OTA** tab of the Web UI, which also checks for new releases. Settings are kept.

To build from source with [PlatformIO](https://platformio.org/) instead:

1. Clone the repository and build the image for your board:

   ```sh
   pio run -e esp32-s3-standard
   ```

   Other environments: `arduino-nano-esp32`, `esp32-p4-eth` (ESP32-P4 v3.1 or later) and
   `esp32-p4-eth-v1` (ESP32-P4 before v3). PlatformIO needs Python 3.10 to 3.14; see
   [Development environment](docs/fork/development.md) to run it with `uvx`.

2. First install: connect the board's `COM` port to the computer and write the full image:

   ```sh
   pio run -e esp32-s3-standard -t upload
   ```

   If the board does not enter download mode, hold **BOOT** while the upload starts. The complete
   image is also in `.pio/build/<env>/firmware.factory.bin`, to write at `0x0` with `esptool`.

3. Later updates go over the network: **Firmware OTA** tab of the Web UI, upload
   `.pio/build/<env>/firmware.bin`. Settings are kept.

## First steps

1. On first boot the board opens the Wi-Fi access point `NUTshell_Config` (password `12345678`).
   Join it; the captive portal opens, otherwise browse to `http://192.168.4.1`.
2. In the **Network** tab, enter your Wi-Fi name and password and press **Initialize Connection**.
   The board restarts on your network as `nutshell-xxxxxx`; reserve its address in your router.
3. Open the board's address and **create the Web UI credentials at once**: the first visitor becomes
   the administrator.
4. In the **NUT Server** tab, set the UPS name (default `ups`) and NUT credentials, which clients need
   to run commands.

A double reset (power off and on within 3 seconds) reopens the access point, to change the Wi-Fi or
recover lost credentials. ESP32-P4 boards have no access point: they use the network cable and
DHCP. Everything else about the Web UI and the settings: [Web UI and settings](docs/user/web-ui.md).

> [!WARNING]
> The Web UI is served over plain HTTP. Use it on a trusted LAN and do not reuse a password you use
> elsewhere.

## NUT clients

Point any NUT client at the board's address, port `3493`, UPS name `ups`:

```sh
upsc ups@192.168.1.50
```

- **Home Assistant**: add the **Network UPS Tools (NUT)** integration with the board's address and
  port 3493.
- **Linux, Proxmox** (`upsmon`): `MONITOR ups@192.168.1.50 1 <user> <password> secondary` in
  `upsmon.conf`, with the NUT credentials of the **NUT Server** tab.
- **Synology, TrueNAS, QNAP**: use their "network UPS" or "NUT server" option with the board's
  address.

Examples for each client: [Setup guide, NUT clients](docs/fork/setup.md#5-nut-clients).

## Development

- Firmware: `pio run -e esp32-s3-standard` (and the other environments above).
- Native unit tests: `pio test -e native`, with GCC or Clang in the `PATH` (on Windows, the UCRT64
  GCC of [MSYS2](https://www.msys2.org/)). Several tests compare the driver tables with the NUT
  sources in `nut_repo/`, downloaded at the commit of `nut_repo.commit` on the first run.
- Web UI end-to-end tests: `npm run e2e` (Playwright). After a change in `data/www/`, run
  `python3 scripts/embed_web.py`.
- Helper script tests: `python3 -m unittest discover -s scripts/tests`.

The rules for contributors and coding agents (TDD, architecture decisions, commit style) are in
[AGENTS.md](AGENTS.md); the architecture decisions are in [docs/adr](docs/adr/index.md).

## Documentation

- [User documentation](docs/user/index.md): supported UPS units, boards and wiring, Web UI and
  settings.
- [Build documentation](docs/fork/index.md): reference hardware, setup guide, OLED display, roadmap,
  development environment.
- [Project documentation](docs/index.md): architecture, decisions, plans and release notes.

## Origins and credits

NUTshell is based on [esp32-nut](https://github.com/maverick1982/esp32-nut) by maverick1982 and its
contributors, who wrote the USB host, the NUT server, the UPS drivers and the Web UI that NUTshell
builds on. It was forked in December 2026 to run on an Eaton Ellipse ECO 650 with a status display,
and is now developed independently: changes from esp32-nut are no longer merged regularly. Issue
numbers in the older documentation and in the UPS list refer to the esp32-nut tracker.

If esp32-nut helped you, consider supporting its author on [Ko-fi](https://ko-fi.com/maverick1982).

NUTshell follows the behaviour of [Network UPS Tools](https://networkupstools.org/), and parts of its
HID-to-NUT tables and driver logic are derived from the NUT sources.

## License

NUTshell is licensed under the **GNU General Public License v3.0 or later**; see [LICENSE](LICENSE).
The source files derived from NUT (GPL v2 or later) carry the copyright notices of the NUT files they
come from, and [NOTICE](NOTICE) lists the third-party components. esp32-nut releases up to v1.8.0
were published under the MIT License and remain available under it.
