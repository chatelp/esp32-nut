---
type: reference
title: "Reference hardware"
description: "Lists the board, cables and power supply used with the Eaton Ellipse ECO 650 and explains the USB-OTG solder jumper."
tags: [fork, hardware, esp32-s3, eaton]
---

# Reference hardware

This document lists the hardware used by the fork and the facts checked before buying it
(2026-12-07).

## Bill of materials

| Part | Product | Notes |
|---|---|---|
| UPS | Eaton Ellipse ECO 650 USB | USB ID `0463:ffff`, USB-B port, tested upstream |
| Board | Heemol "ESP32-S3 development board kit with grey case", ESP32-S3 DevKitC-1 N16R8 | Case, IPEX antenna and screws included |
| UPS cable | deleyCON 0.5 m USB-C to USB-B, USB 2.0 | Goes from the board's native port to the UPS |
| Power | Lemsen 18 W USB-A charger + 2 m USB-A to USB-C cable | Powers the board through the COM port |

A USB 3.0 Type-B plug does not fit the USB 2.0 Type-B socket of the UPS: only USB 2.0 cables
are suitable.

## Board identification

The Heemol board is a clone of the VCC-GND Studio **YD-ESP32-S3** (DevKitC-1 form factor):

- two USB-C ports: **USB** (native ESP32-S3 USB, GPIO19 = D-, GPIO20 = D+) and **COM**
  (USB-to-serial through a WCH **CH343P**);
- WS2812 RGB LED on GPIO48, RST and BOOT buttons, `IN-OUT` and `RGB` solder jumpers on the top
  side, `USB-OTG` jumper on the underside;
- module marked **sparkleIoT XH-S3E N16R8** (16 MB flash, 8 MB PSRAM), not an Espressif
  ESP32-S3-WROOM-1. The chip is an ESP32-S3; the module brand is the only deviation from the
  original YD board.

The `esp32-s3-standard` build targets an 8 MB DIO flash layout. It runs on the 16 MB module and
uses the first 8 MB; PSRAM is not used by that build.

## USB-OTG jumper

The UPS needs 5 V on VBUS to enumerate. On the YD-ESP32-S3 schematic (V1.4), the VBUS of the
native port reaches the board's 5 V rail through a diode, and the `USB-OTG` jumper bypasses that
diode. Bridging it with solder makes the native port **supply** 5 V to the UPS. This is the step
the upstream README requires for generic dual USB-C boards.

- `USB-OTG` (underside, next to the native port): **must be bridged**.
- `RGB` (top side): bridge it to enable the status LED.
- `IN-OUT` (top side): connects USB 5 V to the `5Vin` header pin. Not needed.

Sources: [YD-ESP32-S3 repository](https://github.com/vcc-gnd/YD-ESP32-S3) (board photos, both
sides), [YD-ESP32-S3 schematic V1.4](https://mischianti.org/wp-content/uploads/2023/08/YD-ESP32-S3-SCH-V1.4.pdf),
upstream README "Hardware Requirements & Wiring".

## Case and antenna

The case is two screwed parts and is delivered unassembled: solder the jumpers before closing it.
Both USB-C ports exit through separate slots on the same side. The module has an IPEX connector
and the kit ships an external antenna: connect it.

## Power

The board draws about 0.5 A at most. Any 5 V charger of 1 A or more is sufficient. The charger
must be plugged into a **battery-backed outlet of the UPS**, otherwise the board loses power at
the moment it has to report the outage.
