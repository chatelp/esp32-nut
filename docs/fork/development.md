---
type: reference
title: "Development environment"
description: "Describes how to build, test and flash the firmware from source on macOS."
tags: [fork, development, platformio, macos]
---

# Development environment

This document describes the toolchain used to build the fork on macOS. The upstream rules in
`AGENTS.md` (TDD, ADRs, Conventional Commits) apply to all code changes.

## PlatformIO and Python

The platform pinned in `platformio.ini` (pioarduino 55.03.312-1) requires PlatformIO Core 6.2.0 or
later and Python 3.10 to 3.14. The Homebrew `platformio` formula runs on Python 3.15 and fails with
`Python version must be 3.10, ... 3.14`. Run PlatformIO under Python 3.13 with `uvx` instead:

```sh
alias pio313='uvx --python 3.13 --from platformio==6.2.0 pio'
```

Verified on 2026-12-08: `pio313 run -e esp32-s3-standard` succeeds (RAM 18.3 %, flash 57.8 % of the
4 MB app partition).

## Build

```sh
pio313 run -e esp32-s3-standard
```

Outputs in `.pio/build/esp32-s3-standard/`:

| File | Use |
|---|---|
| `firmware.factory.bin` | Complete image, written at `0x0` for a first install |
| `firmware.bin` | Application only, for an OTA update from the Web UI |

After changing anything in `data/www/`, run `python3 scripts/embed_web.py` before building.

## Flash

First install, board connected through the **COM** port:

```sh
pio313 run -e esp32-s3-standard -t upload
pio313 device monitor -b 115200
```

Later updates: Web UI → Firmware → Open the update page → upload `firmware.bin`.

## Tests

| Suite | Command | Notes |
|---|---|---|
| Native unit tests | `pio313 test -e native` | Downloads `nut_repo/` at the commit pinned in `nut_repo.commit` on first run |
| Helper scripts | `python3 -m unittest discover -s scripts/tests` | |
| Web UI (Playwright) | `npm install && npm run e2e` | |

The native suite must pass before every commit (`AGENTS.md`, "Design and tests").
