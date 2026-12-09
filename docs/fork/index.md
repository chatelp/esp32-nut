---
type: concept
title: "Fork documentation (chatelp/esp32-nut)"
description: "Index of the documents specific to the chatelp fork: hardware, setup, development and roadmap."
tags: [index, fork]
---

# Fork documentation

This folder holds the documents specific to the [chatelp/esp32-nut](https://github.com/chatelp/esp32-nut)
fork. Everything else in `docs/` comes from upstream
([maverick1982/esp32-nut](https://github.com/maverick1982/esp32-nut)) and is kept unchanged so that
upstream merges stay conflict-free.

* [Fork overview](overview.md) - Purpose of the fork, relationship with upstream and the Git workflow.
* [Reference hardware](hardware.md) - Board, cables and power supply used with the Eaton Ellipse ECO 650, and the USB-OTG jumper.
* [Setup guide](setup.md) - Soldering, flashing, first boot, wiring and NUT client configuration.
* [Development environment](development.md) - Building, testing and flashing from source on macOS.
* [Roadmap](roadmap.md) - Planned fork features, starting with MQTT and Home Assistant discovery.
* [OLED status display](oled-display.md) - Screens, data, refresh, burn-in rules, button and pixel layouts of the optional 128x64 SSD1306 display.
* [OLED status display: hardware, wiring and use](oled-display-assembly.md) - Parts, preparation of the 2.42-inch module, wiring diagram, mounting, settings and troubleshooting of the display.
