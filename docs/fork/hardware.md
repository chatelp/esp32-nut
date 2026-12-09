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
| Display (optional) | 2.42" OLED module "2.42OLED-IIC VER 1.1", SSD1309, I²C, white | See [OLED status display: hardware, wiring and use](oled-display-assembly.md) |

A USB 3.0 Type-B plug does not fit the USB 2.0 Type-B socket of the UPS: only USB 2.0 cables
are suitable.

## Board identification

The Heemol board is a clone of the VCC-GND Studio **YD-ESP32-S3** (DevKitC-1 form factor):

- two USB-C ports: **USB** (native ESP32-S3 USB, GPIO19 = D-, GPIO20 = D+) and **COM**
  (USB-to-serial through a WCH **CH343P**);
- WS2812 RGB LED on GPIO48, RST and BOOT buttons, `IN-OUT` and `RGB` solder jumpers on the top
  side, `USB-OTG` jumper on the underside;
- module with an ESP32-S3, 16 MB flash and 8 MB PSRAM (N16R8), not an Espressif
  ESP32-S3-WROOM-1.

The unit received on 2026-12-08 differs from the product photos in two markings, with the same
layout and the same silkscreen labels:

- the PCB underside reads **678AB V0.0.1** instead of the YD-ESP32-S3 marking;
- the module shield reads **ESP32-S3-N16R8 "Wifi+BT MODEL"** (no brand); it has both a PCB
  antenna and an IPEX (u.FL) connector.

Port identification on this unit: with the module on the right and the components facing up,
the **upper** USB-C is `USB` (native) and the **lower** one, next to the USB-to-serial chip, is
`COM`. The underside silkscreen prints `USB` and `COM` next to each port.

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

On the unit received on 2026-12-08, all three jumpers are open. The `USB-OTG` pads are on the
underside, between the two `USB` and `COM` labels.

Once `USB-OTG` is bridged, the VBUS of the native port is tied to the board's 5 V rail. Do not
connect both ports to two different 5 V sources at the same time (for example the computer on
`USB` and the charger on `COM`). Flash through the `COM` port, with the native port connected
to the UPS or left free.

Sources: [YD-ESP32-S3 repository](https://github.com/vcc-gnd/YD-ESP32-S3) (board photos, both
sides), [YD-ESP32-S3 schematic V1.4](https://mischianti.org/wp-content/uploads/2023/08/YD-ESP32-S3-SCH-V1.4.pdf),
upstream README "Hardware Requirements & Wiring".

## Case and antenna

The case is two screwed parts and is delivered unassembled: solder the jumpers before closing it.
Both USB-C ports exit through separate slots on the same side. The module has an IPEX connector
and the kit ships an external antenna: connect it. The module also has a PCB antenna; which of
the two is active depends on a 0 Ω resistor on the module. Compare the Wi-Fi signal shown in
the web UI with and without the external antenna to know which one is in use.

## Power

The board draws about 0.5 A at most. Any 5 V charger of 1 A or more is sufficient. The charger
must be plugged into a **battery-backed outlet of the UPS**, otherwise the board loses power at
the moment it has to report the outage.
