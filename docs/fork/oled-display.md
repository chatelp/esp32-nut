---
type: plan
title: "OLED status display"
description: "Specifies the screens, data, refresh rules, burn-in rules, button and pixel layouts of the optional 128x64 SSD1306 status display."
tags: [fork, display, oled, ssd1306, design]
date: 2026-12-08
---

# OLED status display

This document specifies what the optional OLED display of the bridge shows. It is the visual design
approved on 2026-12-08; the implementation follows it. The interactive mockups (true 128×64
pixels, animated) are in [oled-mockups.html](assets/oled-mockups.html); they draw every screen with
the same coordinates as this document and are the reference when the two disagree on a pixel.

## Hardware and scope

- Panel: SunFounder 0.96" SSD1306, 128×64, monochrome **blue**, I²C address `0x3C`.
- Wiring on the reference board: SDA GPIO 8, SCL GPIO 9, 3V3, GND.
- Button: the board's **BOOT** button (GPIO 0, active low, external pull-up). GPIO 0 is a strapping
  pin only at reset; the firmware does not use it at run time today. RST cannot be used.
- The display is **off by default**. Pins, address and options live in the configuration and the
  web UI (see "Web UI settings").
- Out of scope here: the choice of driver library. Adding a dependency is an architectural change
  that needs the maintainer's agreement first (`AGENTS.md`, ADR rules). The design uses only pixels,
  filled rectangles and one 5×7 bitmap font, so it fits any SSD1306 driver or a minimal one.

## Design principles

- One main screen, readable at a glance; no rotating pages.
- Status labels are raw NUT `ups.status` codes (`OL`, `OL CHRG`, `OB DISCHRG`, `OB DISCHRG LB`).
  Device states with no NUT code use short English labels (`DATA-STALE`, `SETUP AP`, `OTA UPDATE`).
- Always on and dimmed by default; nothing large stays lit in normal operation (inverted bands
  appear only in alerts).

## Fonts and drawing primitives

| Primitive | Size | Use |
|---|---|---|
| Text font | 5×7 glyphs in a 6×8 cell (21 columns), ASCII 32–126 | All labels and values |
| Text ×2 | 5×7 scaled 2× (10×14, 12 px advance) | Boot title only |
| Seven-segment, small | 10×18, stroke 2, 14 px advance | Battery charge on the main screen |
| Seven-segment, large | 16×28, stroke 3, 20 px advance; colon 3×3 dots, 8 px advance | Runtime countdown on battery |
| Icons | 1-bit bitmaps (bell 7×8, client monitor 7×7, bolt 5×7, warning 9×8) | Header and battery |

Seven-segment digits are drawn with filled rectangles; segment corners are left empty so that the
digits read as a UPS front-panel LCD. The bitmaps are in the mockup source.

Coordinates below are `x,y` of the top-left pixel; the screen is 0–127 × 0–63. All layouts keep
column 127 and row 63 free for the pixel shift.

## Common header (rows 0–11)

| Element | Position | Notes |
|---|---|---|
| Status text | 1,2 | `ups.status` code or device-state label |
| Beeper bell | 91,1 (7×8) | `ups.beeper.status`; struck through when disabled; hidden when unknown |
| NUT clients | monitor 101,2 + digit 109,2 | number of connected NUT clients |
| Wi-Fi bars | 4 bars 2 px wide at x 116, 119, 122, 125, heights 2/4/6/8, bottom at row 8 | from RSSI; a dot replaces an unlit bar; a 5×5 cross at 118,1 when the STA link is down |
| Separator | row 11, full width | only when the header is not inverted |
| Inverted header | filled 0,0 127×10, text and icons drawn in black | OB, LB, SETUP AP |

RSSI to bars: ≥ −60 dBm: 4, ≥ −70: 3, ≥ −80: 2, otherwise 1.

## Screens

### Main, on mains: `OL`, `OL CHRG`

| Element | Position | Data |
|---|---|---|
| Battery icon | frame 0,15 24×14, tip 24,19 2×6, fill 2,17 up to 20×10 | `battery.charge` |
| Charge | small 7-segment at 30,13, right-aligned on 3 digits; `%` at 71,24 | `battery.charge` |
| `RT` + runtime | label 82,13; value right-aligned to x 126 | `battery.runtime`, `mm:ss`, `NhMM` from one hour |
| Power | right-aligned at 126,22, `112 W` | `ups.realpower` |
| Output voltage | right-aligned at 126,31, `230 V` | `output.voltage` |
| Load bar | `LD` at 0,40; frame 14,39 88×9; fill 16,41 up to 84×5; value right-aligned at 126,40 | `ups.load` |
| Power history | rows 49–53 (see "Power history") | `ups.realpower` |
| Network line | IP at 0,55; RSSI right-aligned at 126,55 (`-58dBm`) | STA IP, RSSI |

`OL CHRG`: same layout; the bolt bitmap is XOR-drawn in the battery at 9,18 and the fill grows
from the current charge to full, one step per second, then restarts.

Wi-Fi lost (UPS fine, STA down): same screen, header Wi-Fi cross, clients 0, and the network
line reads `Wi-Fi lost, retry N`.

### On battery: `OB DISCHRG`

| Element | Position | Data |
|---|---|---|
| Header | inverted | status code |
| `RT` | 1,16 | label |
| Countdown | large 7-segment `mm:ss`, centred, top at y 15 | `battery.runtime` |
| Values row | charge at 0,45; power centred at y 45; `LD n%` right-aligned at 126,45 | `battery.charge`, `ups.realpower`, `ups.load` |
| Mains trace | dotted row 53 (one pixel every 3) | mains absent |
| Outage line | `OB since` at 0,55; elapsed `mm:ss` right-aligned at 126,55 | time since the switch to battery |

The countdown decreases every second locally and is reset to each new `battery.runtime` value
reported by the UPS.

### Low battery: `OB DISCHRG LB`

Same as on battery, plus the warning bitmap at 2,30. Row 55–62 shows `SHUTDOWN IMMINENT`, centred,
alternating at 1 Hz between inverted (band 0,55 127×8) and normal. This is the only blinking
element of the design.

### UPS disconnected: `DATA-STALE`

Shown when the USB link to the UPS is lost or the data are stale. Normal header (clients, Wi-Fi,
no bell). Unplugged plug drawing in x 1–46, y 23–38 (cable, plug, socket that moves by 1 px every
second, small cross between them). Text at x 52: `UPS USB` (y 15), `link lost` (25),
`since mm:ss` (35), `retry #N` (45). Separator row 53, network line at 55.

### Access point setup: `SETUP AP`

Inverted header. `SSID <ssid>` (0,14), `PASS <password>` (0,24), `WEB  <AP IP>` (0,34), separator
row 45, reason at 0,48 (`Wi-Fi not configured`), `joined: N` at 0,56 (stations on the AP).
The SSID and password are the configured AP credentials (default `NUT_ESP32_Config` /
`12345678`).

### OTA update: `OTA UPDATE`

Normal header (Wi-Fi only). `v<current> > v<new>` centred at y 16; progress frame 4,28 119×11,
fill 6,30 up to 115×7; percentage centred at y 43; `do not unplug` centred at y 55.

### Boot

`ESP32 NUT` in text ×2 centred at y 4; `v<version> chatelp` centred at y 22; three steps at
x 8, y 35/44/53 (`USB host`, `Wi-Fi`, `NUT server`), each with a right-aligned state at x 118:
animated dots while in progress, `ok` when done.

### Button pages: Network (2/3) and System (3/3)

Both keep the common header, so the UPS status stays visible. Body lines at x 0, y 14/22/30/38/46,
bottom line at y 55 with the page number right-aligned at 126.

| Network | System |
|---|---|
| `SSID <ssid>` | `FW   v<version>` |
| `IP   <ip>` | `UP   <d>d hh:mm:ss` |
| `GW   <gateway>` | `CPU  <t>C  heap <n>k` (chip temperature, free heap) |
| `RSSI <dBm>  ch <channel>` | `UPS  <ups.model>` (truncated to 16 characters) |
| `MAC <mac>` | `USB  <vid>:<pid> <ups.mfr>` |
| `NUT <n> clients` · `2/3` | `beeper <ups.beeper.status>` · `3/3` |

## Power history

The band between the load bar and the network line is an oscilloscope of real NUT data. The Eaton
Ellipse ECO reports neither `input.voltage` nor `input.frequency` (see the recorded registry
`test/test_record_replay/golden/eaton_ellipse_eco_650_vid0463_pidffff_issue112.registry.txt`), so
the trace uses `ups.realpower`, which moves with the load.

- One sample every 30 s, 127 samples: about one hour across the screen, newest on the right.
- Auto-scaled to the minimum and maximum of the visible window, drawn as a connected line over
  rows 49 (max) to 53 (min); a flat window draws on row 51.
- Kept in RAM only (127 bytes); empty after a reboot (the line starts from the right).
- On battery the band becomes the dotted mains trace; sampling continues.
- When the UPS does not report `ups.realpower`, `ups.load` is used instead; with neither, a plain
  separator line is drawn.

## Screen selection and refresh

Priority, highest first: OTA › boot › SETUP AP › LB › OB › DATA-STALE › OL CHRG › OL. Wi-Fi lost is
a variant of the main screen, not a separate screen.

- Values are read every second; the frame is sent over I²C only when it differs from the last one.
- A change of `ups.status` switches the screen at once, with no transition, and returns from a
  button page to the main screen.
- Button pages return to the main screen after 30 s without a press.

## BOOT button

- Short press (debounced, released before 2 s): next page, Main › Network › System › Main.
- Long press (held 2 s): starts or ends the night mode. With the schedule on, the long press
  holds until the next start or end of the scheduled night.
- When the display is off, a short press turns it on and does not change the page.

## Night mode

- The night mode either turns the display off or keeps it on at brightness level 1, as set in
  the web UI.
- During the night mode an alert (OB, LB, DATA-STALE, SETUP AP, OTA) shows at once at the normal
  brightness; the night mode returns when the alert clears.
- The optional schedule starts the night mode at a local time and ends it at another, in the
  time zone of the board; the window may cross midnight. Without the time (no NTP
  synchronization yet) the schedule does nothing.
- The button never sends a command to the UPS.

## Burn-in protection

- Always on, low brightness by default (level 2 of 5).
- Pixel shift: the whole frame moves by one pixel every 60 s through four positions,
  (0,0) › (1,0) › (1,1) › (0,1).
- Optional auto-off (default never), with wake-up on alert as for the long press.

## Web UI settings

A new "Display" card behind the login, with these settings stored in the configuration:

| Setting | Values | Default |
|---|---|---|
| Enabled | on / off | off |
| I²C SDA / SCL pins, address | GPIO numbers, `0x3C` / `0x3D` | 8 / 9, `0x3C` |
| Brightness | 1–5 (mapped to the contrast, pre-charge and VCOMH registers) | 2 |
| Rotation | 0° / 180° | 0° |
| Pixel shift | on / off | on |
| Auto-off | never, 10 min, 1 h | never |
| Power history | on / off | on |
| BOOT button | on / off | on |
| Night mode | display off / brightness level 1 | display off |
| Night schedule | on / off, start and end time | off, 22:00 to 07:00 |

## Implementation notes

- Module boundaries follow ADR 0010: the choice of screen, the layouts and the history buffer are
  hardware-free units drawing into a 128×64 1-bit buffer, tested natively (for example, golden
  frames compared pixel by pixel); the I²C driver and the GPIO 0 reader are thin adapters.
- The display reads the same UPS state as the NUT server and the web UI through the existing
  consumer-facing interface; it does not talk to the USB layer.
