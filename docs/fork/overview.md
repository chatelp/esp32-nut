---
type: concept
title: "Project overview"
description: "Describes why NUTshell exists, how it relates to esp32-nut and the Git workflow of the repository."
tags: [fork, git, upstream, nutshell]
---

# Project overview

This document describes the purpose of NUTshell, its relationship with the esp32-nut project it
was forked from, and the Git workflow of the repository.

## Purpose

NUTshell runs on a generic ESP32-S3 board connected to an **Eaton Ellipse ECO 650** (USB ID
`0463:ffff`), so that the UPS is served on the LAN as a NUT server (TCP 3493), with a status display
on the front of the UPS. It started on 2026-12-08 as the fork `chatelp/esp32-nut` of
[maverick1982/esp32-nut](https://github.com/maverick1982/esp32-nut), renamed
[chatelp/nutshell](https://github.com/chatelp/nutshell) on 2026-12-09, in order to:

- add features needed locally, starting with the OLED status display (see the [roadmap](roadmap.md));
- fix bugs found on this hardware;
- keep setup notes for the exact hardware in use ([hardware](hardware.md), [setup](setup.md)).

On 2026-12-09 the project was renamed NUTshell and became independent: it has its own README and
documentation, and changes from esp32-nut are no longer merged regularly. A fix from esp32-nut is
taken case by case, by hand or with `git cherry-pick`.

NUT clients in scope: Home Assistant (NUT integration), Linux / Proxmox hosts (`upsmon`) and
macOS / Windows workstations.

## Why esp32-nut as a base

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
projects) were less complete or less maintained.

## Remotes and branches

| Remote | URL | Use |
|---|---|---|
| `origin` | `https://github.com/chatelp/nutshell.git` | The NUTshell repository: push here |
| `upstream` | `https://github.com/maverick1982/esp32-nut.git` | Read only: source of occasional fixes |

- `main` holds the released NUTshell work.
- Work happens on topic branches named as in `AGENTS.md`.
- Nothing is pushed to `upstream`. A fix worth offering to esp32-nut is prepared on a branch from
  `upstream/main`, without NUTshell-only files, and proposed only with the owner's agreement.

To look at a change in esp32-nut before taking it:

```sh
git fetch upstream --tags
git log --oneline main..upstream/main
git cherry-pick <commit>
```

## Licence

The firmware is GPL-3.0-or-later. Any distributed build must ship with its source and keep the
licence and notices (`LICENSE`, `NOTICE`), including the credit to esp32-nut.
