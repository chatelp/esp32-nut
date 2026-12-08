---
type: concept
title: "Fork overview"
description: "Describes why the chatelp fork exists, how it relates to upstream and how changes flow between them."
tags: [fork, git, upstream]
---

# Fork overview

This document describes the purpose of the `chatelp/esp32-nut` fork and the rules used to keep it
aligned with upstream.

## Purpose

The fork runs the esp32-nut firmware on a generic ESP32-S3 board connected to an
**Eaton Ellipse ECO 650** (USB ID `0463:ffff`), so that the UPS is served on the LAN as a NUT server
(TCP 3493). The fork exists to:

- add features needed locally before, or instead of, their availability upstream (see the
  [roadmap](roadmap.md));
- fix bugs found on this hardware and propose the fixes upstream;
- keep setup notes for the exact hardware in use ([hardware](hardware.md), [setup](setup.md)).

NUT clients in scope: Home Assistant (NUT integration), Linux / Proxmox hosts (`upsmon`) and
macOS / Windows workstations.

## Why esp32-nut

The choice was made on 2026-12-08 after comparing the ESP32 NUT firmwares available on GitHub.

| Criterion | maverick1982/esp32-nut | aronreid/ups-to-esp32 |
|---|---|---|
| Eaton Ellipse ECO 650 | Tested on hardware (README) | Listed from NUT upstream reports only |
| Generic dual USB-C ESP32-S3 | Released images, web installer, OTA | Build from source, no OTA on dev boards |
| Toolchain | PlatformIO + Arduino (pioarduino) | ESP-IDF 5.5.6 |
| Activity | 40 releases, 10 contributors | 41 releases, 1 contributor |
| MQTT / HA discovery | Not yet (upstream plan exists) | Yes |
| Telemetry | None | Check-in enabled by default |

Other candidates (ludoux/esp32-nut-server-usbhid, Borchev/esp32-usb-nut-server, ESPHome-based
projects) were less complete or less maintained. The missing MQTT support is the main gap and is
the first item of the roadmap.

## Remotes and branches

| Remote | URL | Use |
|---|---|---|
| `origin` | `https://github.com/chatelp/esp32-nut.git` | The fork: push here |
| `upstream` | `https://github.com/maverick1982/esp32-nut.git` | Source of updates and target of pull requests |

- `main` follows `upstream/main` plus the merged fork work.
- Work happens on topic branches named as in `AGENTS.md`: `feature/<slug>`, `fix/<slug>`,
  `docs/<slug>`.
- Changes meant for upstream are branched from `upstream/main`, contain no fork-only files
  (`docs/fork/`, `FORK.md`) and follow the upstream conventions in `AGENTS.md` (TDD, Conventional
  Commits, English, `Refs #N`).

## Syncing with upstream

```sh
git fetch upstream --tags
git switch main
git merge upstream/main
git push origin main
```

Fork-only content lives in new files (`FORK.md`, `docs/fork/`) plus one line in `docs/index.md`,
so merges from upstream do not conflict except on that line.

## Licence

The firmware is GPL-3.0. Any distributed build of the fork must ship with its source and keep the
licence and notices (`LICENSE`, `NOTICE`).
