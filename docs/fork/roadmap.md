---
type: plan
title: "Fork roadmap"
description: "Lists the features planned in the fork, starting with MQTT publishing and Home Assistant discovery."
tags: [fork, roadmap, mqtt, home-assistant]
---

# Fork roadmap

This document lists the work planned in the fork. Each item becomes a topic branch and, when it is
of general use, a pull request to upstream.

## 1. MQTT and Home Assistant discovery

Upstream already analysed MQTT in [Supporto MQTT (stato UPS e log)](../plans/mqtt-support.md)
(2026-10-20, not scheduled). The fork follows that analysis so that the work can be proposed
upstream unchanged:

- client: `esp-mqtt`, already in the precompiled Arduino core (no new dependency);
- configuration in `ConfigManager` (broker URI, port, user, password, base topic, TLS, interval,
  discovery on/off); password never returned by the API; new Web UI tab behind the login (ADR 0009);
- topics `esp32-nut/<id>/status`, `esp32-nut/<id>/state` (JSON), `esp32-nut/<id>/availability`
  (Last Will `online` / `offline`);
- publication at a fixed interval and immediately on a change of `ups.status`;
- Home Assistant discovery under `homeassistant/sensor/<id>/.../config`.

Phases, in order:

1. State publication, configuration, Last Will.
2. Home Assistant discovery (main value for this installation).
3. Logs over MQTT as a second `ILogOutput` (ADR 0012).
4. Commands over MQTT: out of scope until the security model is agreed with upstream.

Discovery must be off by default. In this installation, Home Assistant already reads the UPS through
its NUT integration (since 2026-12-08); enabling discovery as well would create a second device for
the same UPS. Turn it on only together with removing the NUT entry in Home Assistant.

Before starting: open or comment an upstream issue to agree on the design with the maintainer, as
`AGENTS.md` requires for architectural additions.

## 2. Hardware validation

- Validate the Heemol board (678AB V0.0.1, N16R8 module) with the Ellipse ECO 650: **done on
  2026-12-08** with v1.22.0 (`esp32-s3-standard`). The UPS is detected through the native port
  (`EatonDriver`), and a mains pull test reports `OB DISCHRG` at once, then `OL` again.
- Report the result upstream (tested models list): pending.
- Record the `usb_diagnostics.json` export of the Ellipse ECO 650 for future regression tests.

## 3. OLED status display

Optional SSD1306 128×64 display (SDA GPIO 8, SCL GPIO 9) with the BOOT button for pages, off by
default. Design approved on 2026-12-08 and extended on 2026-12-09:
[OLED status display](oled-display.md). Hardware, wiring and use:
[OLED status display: hardware, wiring and use](oled-display-assembly.md).

- Implemented on `feature/oled-display` with a driver of its own (no new dependency): main,
  on-battery, alert, boot console and night clock screens; Network, NUT and System pages; VU
  meter, energy flow, NUT terminal and Game of Life; Display tab of the web UI with a thumbnail
  per screen. Running on the reference unit with the 2.42" SSD1309 module.
- Pending: the admin access QR code, which needs a QR encoder and the maintainer's agreement on
  its security.

## Backlog

- Build target using the full 16 MB flash and the PSRAM of the N16R8 module, if a feature needs it.
