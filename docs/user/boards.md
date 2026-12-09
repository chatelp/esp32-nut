---
type: reference
title: "Boards and wiring"
description: "Describes the supported boards, the USB host wiring, the Ethernet options, the status display and the 3D printed case."
tags: [user, hardware, wiring, esp32-s3, esp32-p4, w5500]
---

# Boards and wiring

This document describes the boards NUTshell runs on and how to wire them. The board used to build NUTshell is described in [Reference hardware](../fork/hardware.md).

## Requirements

- **ESP32-S3 or ESP32-P4 Board**: An ESP32-S3 development board, or a supported ESP32-P4 board with Ethernet (see [ESP32-P4 (Ethernet)](#esp32-p4-ethernet)), is **required** because these chips have native USB OTG Host capabilities. Standard ESP32 or ESP32-C3 will not work.
- **W5500 Ethernet module (optional, ESP32-S3)**: for a wired network instead of Wi-Fi, an external W5500 module or a board with one built in (see [Ethernet with a W5500 module](#ethernet-with-a-w5500-module-esp32-s3)).
- **USB OTG Cable**: An adapter to plug the UPS USB cable into the ESP32-S3. The Waveshare ESP32-P4-ETH needs a different cable (see [ESP32-P4 (Ethernet)](#esp32-p4-ethernet)).
- **USB hubs and active extension cables**: a long USB cable with a built-in booster contains a USB hub. On the ESP32-P4 High-Speed port, a high-speed hub hides the UPS (a full-speed device): the ESP-IDF USB host stack cannot reach a full-speed device behind a high-speed hub. Use a passive cable, or put a full-speed-only USB isolator (ADuM3160-based) between the board and the cable. On the ESP32-S3, whose USB port is full-speed only, such a cable should work without the isolator (not tested). ([#113](https://github.com/maverick1982/esp32-nut/issues/113))

## Typical Dual USB-C Board Setup (e.g., Generic ESP32-S3 DevKit)
Many generic ESP32-S3 boards with two USB-C ports have hidden solder pads on the back to enable Host mode. To achieve a clean setup without manually soldering wires to GPIOs:
1. **Solder the "USB-OTG" pads**: Find the two pads labeled `USB-OTG` on the back of the board and bridge them with solder. This routes 5V power to the `USB` port, enabling it to act as a Host to power the UPS USB interface.
2. **Solder the "RGB" pads (Optional)**: Bridge the `RGB` pads if you want to enable the built-in status LED.
3. **Power**: Connect a USB wall charger to the port labeled `COM` (or `UART`).
4. **Data**: Connect a USB-C OTG adapter to the port labeled `USB`, and plug the UPS into it.

## Arduino Nano ESP32

The `arduino-nano-esp32` PlatformIO environment targets the Arduino Nano ESP32 (ESP32-S3, 16 MB flash). Its USB-C connector is the chip's only USB OTG controller, so the firmware uses a generic ESP32-S3 Arduino variant without Arduino's CDC, DFU or double-tap recovery code. This leaves the controller exclusively to ESP-IDF USB Host and keeps ESP32-NUT's double reset available for Wi-Fi recovery.

Build it with `pio run -e arduino-nano-esp32`. The USB-C serial port and Arduino DFU are unavailable while this firmware runs; use the Web UI/System Logs, Wi-Fi OTA, or the hardware UART pins for diagnostics. For a first install or recovery, enter ROM download mode by connecting **B1 to GND** during reset, then flash the complete image with the Web Installer or `esptool` at `0x0`.

The UPS needs host VBUS as well as D+, D- and GND. **Hardware tested:** a USB-C OTG adapter with a USB-A host port and USB-C power input, powered by an Apple 5 W USB-A power adapter, enumerated and reported data from CyberPower CP1500PFCLCDa and CP685AVRG UPSes. Use a power supply suitable for both the Nano and the UPS; this result does not guarantee the current capacity of every adapter or UPS combination.

## ESP32-P4 (Ethernet)

An ESP32-P4 board with a wired Ethernet port can take the place of the ESP32-S3:
- **Supported boards**: Waveshare ESP32-P4-ETH (also the PoE version), Waveshare ESP32-P4-WIFI6-POE-ETH (tested, [#108](https://github.com/maverick1982/esp32-nut/issues/108); its ESP32-C6 Wi-Fi chip is not used, the board runs on Ethernet), Waveshare ESP32-P4-NANO (tested by [Z3r0Auth](https://github.com/Z3r0Auth) on a v3 board, [#119](https://github.com/maverick1982/esp32-nut/issues/119); same Ethernet wiring, its ESP32-C6 is not used either) and boards that follow the Espressif reference design (IP101 PHY). A board wired differently needs its own profile: open an issue.
- **UPS**: on the USB 2.0 High-Speed port (the 4-pin header J3 on the Waveshare ESP32-P4-ETH). On that board, the USB-C port is not a host port: an OTG adapter on it never sees the UPS. Use a JST 1.25 mm 4-pin to USB-A socket cable on J3, with all four wires: the UPS needs the 5V line to detect the host, and it does not show up with only GND, D- and D+ connected. On the Waveshare ESP32-P4-NANO the High-Speed port is the USB-A socket: plug the UPS cable straight in, no adapter needed. ([#140](https://github.com/maverick1982/esp32-nut/discussions/140))
- **Network**: cable only. The address comes from DHCP and the host name is `esp32-nut-xxxxxx` (last 3 bytes of the MAC address). There is no Wi-Fi and no access point.
- **Two images, one per chip revision**:

| Image | Chip revision | Hardware tests |
| :--- | :--- | :--- |
| ESP32-P4 v3.1 or later | v3.1 and later (current production) | Tested by [rtadams89](https://github.com/rtadams89) on a v3.2 board, with a UPS ([#94](https://github.com/maverick1982/esp32-nut/issues/94)) |
| ESP32-P4 before v3 | v1.x (early boards) | Tested by [rtadams89](https://github.com/rtadams89) on a v1.3 board, with a UPS |

To find the revision, run `esptool chip-id` (`esptool.py chip_id` with esptool v4; the output says `Chip is ESP32-P4 (revision v1.3)`) or look for `chip revision: v1.3` in the serial boot log. Revisions v2.x and v3.0 are not supported by either image. An image for the wrong revision is refused, by the bootloader on a full install and by the board on an OTA update, so you can simply install the other one.

Thanks to [rtadams89](https://github.com/rtadams89) for the ESP32-P4 and Ethernet support.

## Ethernet with a W5500 module (ESP32-S3)

An ESP32-S3 can use wired Ethernet through a W5500 SPI module: an external module wired to the DevKit, or a board with a built-in W5500. There is no common pinout among these boards, so you always enter the pins yourself in the **Network** tab ([#64](https://github.com/maverick1982/esp32-nut/issues/64)).

- **Wires**: SCK, MOSI, MISO and CS are required; INT and RST are optional. Power the module from 3.3 V and connect GND. Without INT the board reads the chip at regular intervals; without RST there is no hardware reset of the module.
- **Pins that cannot be used** (the page refuses them): GPIO 19-20 (USB port of the UPS), 22-25 (not present on the ESP32-S3), 26-37 (flash and PSRAM), 43-44 (serial console), the status LED pins (48 and 38 on the DevKit) and the same GPIO in two fields.
- **Strapping pins** (GPIO 0, 3, 45, 46) are allowed with a warning: the board may not start if the module pulls one of them high or low at power-on.
- **Turning it on**: in the **Network** tab, section **Ethernet module (W5500)**, turn on **Use a W5500 module**, enter the GPIOs and save. The board restarts. The example values in grey (SCK 12, MOSI 11, MISO 13, CS 10, INT 9, RST 14) are six adjacent pins on the DevKitC-1 header, none of them a strapping pin.
- **Link to use**: with the module on, the W5500 section offers three choices. Only one link is active at a time, and the board has the same hostname on both (the one of the **Network** tab, or the default `esp32-nut-xxxxxx`).
  - **Automatic** (the default): Ethernet when the cable has a link and gets an address by DHCP, otherwise Wi-Fi. If the cable is unplugged while the board runs, it switches to Wi-Fi within 30 s, and goes back to Ethernet when the cable is connected again; each switch leaves a line in the **System Log**. If the cable has a link but the router gives it no address, the board stays on Wi-Fi and tries the cable again once it is replugged, or after 5 minutes. The switch needs a configured Wi-Fi network: it never goes to or from the access point.
  - **Ethernet**: cable only. Without a cable the board stays offline and says so in the **System Log**; it uses Wi-Fi only if the W5500 does not answer, so wrong pins cannot lock you out. Use the double reset to reach the access point.
  - **Wi-Fi**: Wi-Fi only, the W5500 is not used.
- **Same address on both links**: on a board with Wi-Fi the W5500 uses the Wi-Fi MAC address, so the router sees one device and gives it the same address by cable and by Wi-Fi. A DHCP reservation for that MAC address covers both links. The board never holds an address on both at once: going back to Ethernet it turns Wi-Fi off first, then asks for the address by cable, so it is offline for a few seconds.
- **After a switch** the NUT server closes the open sessions, so NUT clients (Home Assistant, upsmon) reconnect at once. The NUT, syslog and NTP settings apply to both links.
- **Fallback at startup**: in Automatic, if the W5500 does not answer (wrong pins, no module), the cable has no link within 5 s, or the router gives no address within 15 s, the board starts on Wi-Fi, or in access point mode when Wi-Fi is not configured. In Ethernet mode only a W5500 that does not answer sends the board to Wi-Fi. The **System Log** and the W5500 section say why. The double reset always starts the access point.
- **First start of a board with a built-in W5500**: the board starts in access point mode as usual. Enter the pins and turn the module on from the access point (or after setting up Wi-Fi): after the restart the board joins the network by cable.

**Known pins.** Verify them against your board's schematic; send a PR to add a board.

| Board | SCK | MOSI | MISO | CS | INT | RST | UPS USB port | Source |
| :--- | :-: | :-: | :-: | :-: | :-: | :-: | :--- | :--- |
| External module on an ESP32-S3 DevKit (Mickel4711) | 12 | 11 | 13 | 10 | 9 | 3 | `USB` port of the DevKit | [#94](https://github.com/maverick1982/esp32-nut/issues/94), tested ([#64](https://github.com/maverick1982/esp32-nut/issues/64)) |
| Waveshare ESP32-S3-ETH / ESP32-S3-POE-ETH | 13 | 11 | 12 | 14 | 10 | 9 | USB-C, not documented as a host port: an OTG adapter may be needed | [Waveshare wiki](https://www.waveshare.com/wiki/ESP32-S3-ETH), tested with the PoE module ([#64](https://github.com/maverick1982/esp32-nut/issues/64)) |
| LilyGO T-ETH-Lite S3 | 10 | 12 | 11 | 9 | 13 | 14 | Not known | [`utilities.h`](https://github.com/Xinyuan-LilyGO/LilyGO-T-ETH-Series) (the wiki gives different values) |

## Status display (ESP32-S3)

The optional OLED status display has its own guide: [OLED status display: hardware, wiring and use](../fork/oled-display-assembly.md).

## 3D Printed Case (Optional)

Turn your bare ESP32-S3 board into a finished product! We have designed a sleek 3D-printable case for this project.

<img src="../../hardware/case/images/case-front-green-light.jpg" width="400" alt="3D Printed Case Front">

Download the ready-to-print files from your favorite platform:
- [**Printables**](https://www.printables.com/model/1794471-case-esp32-nut-server-bridge)
- [**Thingiverse**](https://www.thingiverse.com/thing:7389257)

Source `.3mf` models, original `.f3d` CAD files, and additional photos are available in the [`hardware/case`](../../hardware/case) directory.
