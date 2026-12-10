---
type: reference
title: "OLED status display: hardware, wiring and use"
description: "Lists the parts of the optional OLED status display, describes the preparation of the 2.42-inch module, the wiring to the ESP32-S3 DevKit, the mounting, the settings and the troubleshooting."
tags: [fork, display, oled, ssd1309, hardware, wiring]
date: 2026-12-09
---

# OLED status display: hardware, wiring and use

This document describes how to build and use the optional OLED status display of the fork on the
[reference hardware](hardware.md). The screens, their pixel layouts and the refresh rules are
specified in [OLED status display](oled-display.md); this document covers the parts, the wiring,
the mounting and the settings.

## Parts

| Part | Product | Notes |
|---|---|---|
| Display | 2.42" OLED module "2.42OLED-IIC VER 1.1", SSD1309 controller, 128×64, white | I²C, 4 pins at 2.54 mm: `GND`, `VDD`, `SCL`, `SDA`; 3.3–5 V supply |
| Header | 4 pins of a 2.54 mm male pin header, straight or right-angle | Soldered on the module; a straight header is bent to 90° before soldering |
| Wires | 4 Dupont female-to-female jumper wires, about 20 cm | One per pin; a 4-way Dupont housing keeps them together |
| Fixing | Double-sided foam tape | Holds the module on the front of the UPS |
| Tools | Soldering iron, solder, flux | For the header and the `D2` bridge |

Any SSD1306-compatible 128×64 I²C panel works with the same firmware, for example the 0.96"
SSD1306 modules. The layouts are the same; only the physical size changes. The 2.42" module is
used because a pixel is about 0.43 mm, which keeps the 5×7 font readable from a distance.

Search terms that find a suitable 2.42" module: `OLED 2.42 SSD1309 I2C 4 pin`. Discard the
"SPI 7 pin" and "24-pin" variants: the firmware drives I²C only.

## Preparing the 2.42" module

The module of the reference unit came without a header and with its I²C acknowledge disabled.

1. **Bridge `D2`.** On the back of the module, the silkscreen under the address jumpers reads
   "如需ACK应答，请短接D2" ("short D2 to get the ACK reply"). Without the bridge the panel does
   not acknowledge I²C bytes, and the firmware logs `No SSD1306 at 0x3C`. Put a little flux on the
   two `D2` pads and join them with a drop of solder. Leave `D1` as it is.
2. **Keep the address jumpers as delivered.** The module answers at `0x3C`, the default of the
   firmware. A module set to `0x3D` works once the address is changed in the web UI.
3. **Solder the header on the pin row at the edge of the module** (`GND`, `VDD`, `SCL`, `SDA`).
   To keep the back flat, bend the long pins of a straight header to 90° flush with the plastic
   before soldering, insert the short pins from the component side with the bent pins pointing
   outwards, and solder on the display side. Bending after soldering stresses the pads. Do not
   heat the glass or the orange flex cable of the panel.
4. Cut the pins flush on the display side.

## Wiring

![Wiring of the OLED module to the ESP32-S3 DevKit](assets/oled-wiring.svg)

| Module pin | Board pin | Notes |
|---|---|---|
| `GND` | `GND` | End of the row, next to the USB-C ports |
| `VDD` (or `VCC`) | `3V3` | Other end of the row; never `5Vin` |
| `SCL` | GPIO 9 | |
| `SDA` | GPIO 8 | |

The four board pins are all on the header row next to the native `USB` port (`J1` on the
YD-ESP32-S3 schematic). Seen from the underside of the board, where the pin names are printed,
with the USB-C ports on the right, the row reads from right to left: `GND`, `5Vin`, 14, 13, 12,
11, 10, **9**, 46, 3, **8**, 18, 17, 16, 15, 7, 6, 5, 4, RST, `3V3`, `3V3`.

- Wire by the names printed on the module and on the board, never by the colours of a cable. The
  first panel of the reference unit came with a cable whose black and red wires carried SDA and
  SCL; with the usual colour convention all four wires ended on the wrong pins.
- `5Vin` is next to `GND`. Leave it free.
- GPIO 8 and 9 are free on this board. The web UI refuses the GPIOs the board reserves: 0 (BOOT
  button), 19 and 20 (USB port of the UPS), 26 to 37 (flash and octal PSRAM), 43 and 44 (serial
  console) and 48 (status LED). Avoid also the strapping pins 3, 45 and 46, which the web UI
  accepts.
- Disconnect the power before moving a wire.

## Mounting

- Fix the module on the front of the UPS with double-sided foam tape on its back. The tape also
  covers the solder joints.
- The board stays next to the UPS in its case. Route the Dupont wires so that they do not pull on
  the header of the module; a dot of hot glue or Kapton tape on the back of the module relieves
  the joints.
- Mount the module with its header on the side the wires come from. A module mounted upside down
  is corrected by the 180° rotation setting.

## Firmware settings

The display is off by default. It is configured in the web UI, tab **Display**, which appears only
on boards that can drive a display. The settings apply at once, without a restart.

| Setting | Default | Effect |
|---|---|---|
| Enabled | off | Turns the display on |
| SDA, SCL, address | 8, 9, `0x3C` | Wiring of the panel |
| Brightness | 2 | Levels 1–5, mapped to the contrast, pre-charge and VCOMH registers |
| Rotation | 0° | 180° for a module mounted upside down |
| Pixel shift | on | Moves the whole frame by one pixel every minute against burn-in |
| Auto-off | never | 10 min or 1 h without a button press; an alert turns the display back on |
| Power history | on | The power curve of the last hour on the main screen |
| BOOT button | on | Pages and night mode with the board's BOOT button |
| Night mode | display off | Display off, or night clock at brightness level 1 (setting in the Night schedule box) |
| Night schedule | off, 22:00–07:00 | Starts and ends the night mode at fixed times |
| After a page change | back after 30 s | Back after 30 s or 5 min, stay, or carousel of 10 s per screen |
| Admin access QR code | on | A double press of BOOT shows a one-use QR code that opens an admin session |
| Secondary screens | all on | One switch per screen, each with a thumbnail of the screen |

## Use

- **Main screen**: UPS status, battery charge, runtime, output voltage, load, live power and the
  power curve of the last hour. On battery, low battery, stale data, setup access point and OTA
  update, the screen changes at once.
- **BOOT button**: a short press shows the next screen: Main, Network, NUT, System, VU meter,
  Energy flow, NUT terminal, Game of Life. A press of 2 s starts or ends the night mode. While the
  display is off, a short press turns it on without changing the page.
- **Admin access QR code**: a double press of BOOT shows for 60 s a QR code. Scanned with a phone
  on the same network, it opens the web UI with an admin session, without the password. Each code
  works once and for 2 minutes; the screen then shows `ADMIN OPENED` with the phone's address. A
  short press leaves the code, an alert replaces it and cancels it. The code needs the Wi-Fi
  address of the board, so it does not show in access point mode. Anyone who sees the screen can
  use the code: turn the setting off when the UPS is in a shared place.
- **Boot**: a console screen lists the start-up steps (USB host, UPS, Wi-Fi, IP address, NUT
  server) until the board is ready.
- **NUT terminal**: shows the last NUT requests and replies. The argument of `PASSWORD` is never
  shown.

## Troubleshooting

| Symptom | Cause and fix |
|---|---|
| The system log shows `No SSD1306 at 0x3C on SDA 8 / SCL 9` | The panel does not answer on the bus. Check the `D2` bridge, then the wiring against the silkscreen, then try the address `0x3D` |
| The module LED is lit but the screen stays dark | Power arrives but SDA or SCL is on the wrong pin, often after wiring by cable colours |
| The image is very faint | Raise the brightness; level 1 is meant for the night. A panel that stays faint at level 5 is worn or defective: the first 0.96" panel of the reference unit was replaced for this reason |
| The image is upside down | Turn on the 180° rotation |
| The BOOT button does nothing | Turn on the BOOT button setting; at least one secondary screen must be enabled for a page change |

The display has no effect on the NUT server or the web UI: a panel that does not answer only stays
dark.
