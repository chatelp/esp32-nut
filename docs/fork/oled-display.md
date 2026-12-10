---
type: plan
title: "OLED status display"
description: "Specifies the screens, data, refresh rules, burn-in rules, button and pixel layouts of the optional 128x64 SSD1306 status display."
tags: [fork, display, oled, ssd1306, design]
date: 2026-12-08
---

# OLED status display

This document specifies what the optional OLED display of the bridge shows. It is the visual design
approved on 2026-12-08 and extended on 2026-12-09 (geek extras, secondary screens, night clock);
the implementation follows it. The interactive mockups (true 128×64 pixels, animated) are in
[oled-mockups.html](assets/oled-mockups.html) for the screens of 2026-12-08 and in
[oled-mockups-2in42.html](assets/oled-mockups-2in42.html) for the 2.42" panel, the night mode and
the extensions of 2026-12-09. They draw every screen with the same coordinates as this document and
are the reference when the two disagree on a pixel.

## Hardware and scope

- Panel: 2.42" module "2.42OLED-IIC VER 1.1", SSD1309 controller (SSD1306 command set), 128×64,
  monochrome **white**, I²C address `0x3C`, mounted on the front of the UPS. Active area about
  55 × 27.5 mm (typical value), so a pixel is about 0.43 mm. The first 0.96" SSD1306 blue panel
  was defective and is no longer used; the layouts are the same on both.
- Wiring on the reference board: SDA GPIO 8, SCL GPIO 9, 3V3, GND.
- Button: the board's **BOOT** button (GPIO 0, active low, external pull-up). GPIO 0 is a strapping
  pin only at reset; the firmware does not use it at run time today. RST cannot be used.
- The display is **off by default**. Pins, address and options live in the configuration and the
  web UI (see "Web UI settings").
- Out of scope here: the choice of driver library. Adding a dependency is an architectural change
  that needs the maintainer's agreement first (`AGENTS.md`, ADR rules). The design uses only pixels,
  filled rectangles and one 5×7 bitmap font, so it fits any SSD1306 driver or a minimal one.

## Design principles

- One main screen, readable at a glance. Secondary screens are opt-in, reached with the BOOT
  button or an optional carousel, and every screen keeps the common header so that the UPS status
  stays visible.
- Status labels are raw NUT `ups.status` codes (`OL`, `OL CHRG`, `OB DISCHRG`, `OB DISCHRG LB`).
  Device states with no NUT code use short English labels (`DATA-STALE`, `SETUP AP`, `OTA UPDATE`).
- Always on and dimmed by default; nothing large stays lit in normal operation (inverted bands
  appear only in alerts).

## Fonts and drawing primitives

| Primitive | Size | Use |
|---|---|---|
| Text font | 5×7 glyphs in a 6×8 cell (21 columns), ASCII 32–126 | All labels and values |
| Seven-segment, small | 10×18, stroke 2, 14 px advance | Battery charge on the main screen |
| Seven-segment, large | 16×28, stroke 3, 20 px advance; colon 3×3 dots, 8 px advance | Runtime countdown on battery |
| Icons | 1-bit bitmaps (bell 7×8, client monitor 7×7, bolt 5×7, warning 9×8) | Header and battery |

Seven-segment digits are drawn with filled rectangles; segment corners are left empty so that the
digits read as a UPS front-panel LCD. The bitmaps are in the mockup source.

Coordinates below are `x,y` of the top-left pixel; the screen is 0–127 × 0–63. All layouts keep
column 127 and row 63 free for the pixel shift, except the hub of the VU meter, which reaches
row 63 (its last row is lost in two of the four shift positions).

## Common header (rows 0–11)

| Element | Position | Notes |
|---|---|---|
| Status text | 1,2 | `ups.status` code or device-state label |
| Beeper bell | 91,1 (7×8) | `ups.beeper.status`; struck through when disabled; hidden when unknown |
| NUT clients | monitor 101,2 + digit 109,2 | number of connected NUT clients |
| Wi-Fi bars | 4 bars 2 px wide at x 116, 119, 122, 125, heights 2/4/6/8, bottom at row 8 | from RSSI; a dot replaces an unlit bar; a 5×5 cross at 118,1 when the STA link is down |
| Clock | 49,2, `HH:MM` | local time (`sys.clock_min`, NTP); on every screen with this header; hidden without the time and when the status text ends right of x 45 (OB and LB bands) |
| Separator | row 11: dashes of 2 lit and 2 dark pixels that move by one pixel to the left at each one-second read of the UPS ("living separator"); the mockup animation moves them to the right, the firmware follows this text | only when the header is not inverted; a frozen separator means the firmware is stuck |
| Inverted header | filled 0,0 127×10, text and icons drawn in black | OB, LB, SETUP AP |

RSSI to bars: ≥ −60 dBm: 4, ≥ −70: 3, ≥ −80: 2, otherwise 1.

## Screens

### Main, on mains: `OL`, `OL CHRG`

| Element | Position | Data |
|---|---|---|
| Battery icon | frame 0,15 24×14, tip 24,19 2×6, fill 2,17 up to 20×10 | `battery.charge` |
| Charge | small 7-segment at 30,13, right-aligned on 3 digits; `%` at 71,24 | `battery.charge` |
| `RT` + runtime | label 82,13; value right-aligned to x 126 | `battery.runtime`, `mm:ss`, `NhMM` from one hour |
| Output voltage | right-aligned at 126,22, `230 V` | `output.voltage` |
| Power history | x 0–126, rows 40–53 (see "Power history") | `ups.realpower` |
| Load | `LD n%` at 0,56 | `ups.load` |
| Live power | `PWR <n> W` right-aligned at 126,56, under the newest point of the history | `ups.realpower` |

`OL CHRG`: same layout; the bolt bitmap is XOR-drawn in the battery at 9,18 and the fill grows
from the current charge to full, one step per second, then restarts.

The main screen has no network line since 2026-12-09 (variant C of the mockups): the IP, the
RSSI and the Wi-Fi state are on the Network screen. Wi-Fi lost (UPS fine, STA down): same
screen, header Wi-Fi cross, clients 0; the Network screen shows `Wi-Fi lost, retry N` in place
of its `IP` line. N counts the reconnection attempts (one every 15 s) since the link was lost;
`, retry N` is left out while N is 0.

### On battery: `OB DISCHRG`

| Element | Position | Data |
|---|---|---|
| Header | inverted | status code |
| `RT` | 1,16 | label |
| Countdown | large 7-segment `mm:ss`, centred, top at y 15 | `battery.runtime` |
| Values row | charge at 0,45; power centred at y 45; `LD n%` right-aligned at 126,45 | `battery.charge`, `ups.realpower`, `ups.load` |
| Mains trace | dotted row 53 (one pixel every 3), with or without the power history | mains absent |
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
`since mm:ss` (35), `retry #N` (45). Separator row 53, network line at 55. N counts the USB
recovery actions (interface restarts and USB port power cycles) since the link was lost, or since
boot when the UPS never answered; the line is left out while N is 0.

### Access point setup: `SETUP AP`

Inverted header. `SSID <ssid>` (0,14), `PASS <password>` (0,24), `WEB  <AP IP>` (0,34), separator
row 45, reason at 0,48 (`Wi-Fi not configured`), `joined: N` at 0,56 (stations on the AP).
The SSID and password are the configured AP credentials (default `NUTshell_Config` /
`12345678`).

### OTA update: `OTA UPDATE`

Normal header (Wi-Fi only). `v<current> > v<new>` centred at y 16; progress frame 4,28 119×11,
fill 6,30 up to 115×7; percentage centred at y 43; `do not unplug` centred at y 55.

### Boot

A logo splash, then a retro console, chosen on 2026-12-09 (variant 3 of the mockups). It
replaces the boot screen of 2026-12-08. The splash was added on 2026-12-10 with the NUTshell
identity.

- Splash, for 2 s from the first frame of the boot screen: the NUTshell logo (a hex nut with the
  power symbol in its hole, 32×32, `DisplayGlyphs::NUT_LOGO`) at 48,4; `NUTshell` centred at
  y 42; `v<version>` centred at y 53. No title band.
- Then the console. A line that appeared during the splash is typed from the end of the splash.
  When every step is done before the splash ends, the console shows only for the rest of the
  one-second hold after `ready`.
- Inverted title band 0,0 127×9 with `NUTshell v<version>` in black at 1,1.
- Then one line every 8 rows from y 10 (six lines at most, y 10 to 50), each typed in at
  4 characters per frame of 125 ms when it appears:

| Line | Appears when | End of line |
|---|---|---|
| `usb host` | at once | dots growing while in progress; padded with `.` to 19 columns then `ok` when the USB step is done |
| `ups <ups.mfr> <ups.model>` (cut at 21 characters) | the UPS is identified | none |
| `wifi <ssid>` | the Wi-Fi step starts | dots, then `ok` as for USB |
| `ip <ip>` | the STA link has an address | none |
| `nut :<port>` | the NUT step starts | dots, then `ok` as for USB |
| `ready` | the three steps are done | none |

- A 5×7 block cursor blinks at 1 Hz one column right of the last character typed.
- The screen stays up to one second after `ready`, then the normal screen selection applies.
- A line whose data never comes (no UPS, no Wi-Fi) stays at its dots. The boot screen ends one
  second after `ready`, or 30 s after boot when a step is still not done: the normal screens then
  show what is missing (UPS lost, Wi-Fi lost, setup access point).

### Night clock

Replaces the main screen while the night mode runs at brightness level 1 (not while it turns the
display off). No header. A block of 84×39 pixels: `HH:MM` in large 7-segment at its top-left;
below it at +32 rows, the moon bitmap (7×7) at +2 and `<ups.status> <charge>% <realpower>W` at +12
(for example `OL 100% 112W`). The block jumps every minute inside x 0–42 and y 0–24, to
x = (17 + 23·n) mod 43, y = (5 + 11·n) mod 25 at minute n: at least 20 pixels across and 11 down
or up, so that the move is seen, and every place once in 1075 minutes against burn-in (decided on
2026-12-10; the first design moved one pixel a minute). Without the time, `--:--` is drawn.

### Secondary screens

Reached with the BOOT button in this order, each one enabled or disabled in the web UI:
Network › NUT › System › VU meter › Energy flow › NUT terminal › Game of Life. All keep the common
header (with the clock). On the first three, the page number `n/N` is right-aligned at 126,55,
where N counts the enabled screens plus the main screen. The other four fill the screen: for 2 s
after a page change, `n/N` shows in an inverted badge at the bottom right (x up to 126, rows 54–62),
over what the page draws there.

#### Network

| Element | Position | Data |
|---|---|---|
| `SSID <ssid>` | 0,14; `ch <channel>` right-aligned at 126,14 | Wi-Fi |
| `IP   <ip>`, `GW   <gateway>` | 0,22 and 0,30 | Wi-Fi |
| RSSI graph | 87 columns x 0–86, rows 39–45, auto-scaled with a minimum span of 10 dB; value `-58dBm` right-aligned at 126,38 | RSSI sampled every 10 s (87 samples, about 15 min) |
| `MAC <mac>` | 0,47 | Wi-Fi |
| `NUT <n> clients` | 0,55 | NUT clients |

#### NUT

| Element | Position | Data |
|---|---|---|
| Clients | one line per session at 0,14 / 0,22 / 0,30: peer IP, session duration right-aligned at 126 (`mm:ss`, `NhMM` from one hour); a fourth session or more turns the third line into `+N more` | NUT sessions |
| Request rate | graph x 0–86, rows 39–45, minimum span 10; value `n/min` right-aligned at 126,38 | requests per minute, 87 samples |
| `req total <n>` | 0,47 | requests since boot |
| `NUT :<port>` | 0,55 | listening port |

#### System

| Element | Position | Data |
|---|---|---|
| Uptime | days in small 7-segment at 0,14, `d` at 27,25, `hh:mm:ss` at 0,35 | `uptime_s` |
| Chip temperature | `CPU <t>C` right-aligned at 126,14; graph x 58–126, rows 24–39, minimum span 4 °C | sampled every minute, 69 samples |
| `FW <version>` | 0,45; `heap <n>k` right-aligned at 126,45 | firmware, free heap |
| `<ups.model>` | 0,55 (truncated to 16 characters) | UPS |

The USB VID:PID and the beeper state leave this page: the first stays in the web UI, the second
is the bell of the header.

#### VU meter

Analog dial of `ups.realpower`. Pivot at 63,74 (below the screen). Arc of radius 56 from −50° to
+50°; a tick every 50 W from radius 53 (radius 51 every 100 W); labels `0` at 12,47, `200` centred
at y 26, `400` at 105,47. Full scale is `ups.realpower.nominal` when the UPS reports it, otherwise
400 W. The needle goes from radius 12 to 52; the hub is a filled 13×5 rectangle at 57,59. The peak
of the last minute is a 4-pixel T mark at radius 58, as in the mockup. Bottom line: `<n>W` at 0,56, `pk <n>` (peak)
right-aligned at 126,56.

#### Energy flow

Pixel-art socket (frame 3,24 19×19), UPS (frame 50,22 27×23 with `UPS` and a 13-pixel battery
gauge) and computer (screen frame 103,23 23×16, stand and foot). Cables on rows 32–34, x 24–48 and
79–101: packets 2×3 every 6 pixels move towards the load at a speed proportional to
`ups.realpower`. Labels at y 48: `output.voltage` under the socket, `battery.charge` under the
UPS, `ups.realpower` under the computer. Bottom line: `mains` or `from battery` at 0,56,
`RT <runtime>` right-aligned. On battery the socket is crossed, its cable becomes dotted and
still, and the header is inverted as everywhere.

#### NUT terminal

The last NUT exchanges as a console, six lines at y 14 to 54: a request line
`<last byte of the client IP>><command>` (without the UPS name, cut at 21 characters) and a
reply line `  < <value>`. The newest exchange is typed in over one second, its request then its
reply, with a 5×7 block cursor blinking at 1 Hz right after the last character (x = 6 × characters).

#### Game of Life

Conway's Game of Life on 63×25 cells of 2×2 pixels in rows 13–62, wrapped at the edges, one
generation every half second. At each generation `round(ups.load / 6)` gliders are added at
random places. The grid is seeded again when fewer than 60 cells live and when `ups.status`
changes.

### Admin access QR code

Outside the cycle: a double short press of BOOT shows it for 60 s, so it needs someone in front
of the UPS. No header. A QR code of version 2 (25×25 modules), 2×2 pixels per module, at x 4–53,
y 7–56, with the dark screen as quiet zone. Right column at x 62: `ADMIN` (y 3), `scan me` (y 12),
the remaining display time `0:SS` in small 7-segment at y 25, `one use` (y 47), `2 min` (y 56).

- The QR encodes `HTTP://<ip>/Q/<TOKEN>` in alphanumeric mode (upper case, so that version 2
  holds it). The token is new at each display, random (`esp_random`), at least 12 base-32
  characters, valid once and for 2 minutes from the display.
- The web route exchanges a valid token for a normal admin session cookie, the same as after a
  login with the password, then forgets the token. An expired or used token gets the login page.
- After the exchange the screen shows `ADMIN OPENED`, `from <client IP>`, `session as admin`,
  `link now used up` for 5 s, then returns to the previous screen.
- The QR is drawn at the day brightness, also during the night mode. An alert replaces it at
  once and cancels the token.
- The double press must be told apart from a single press: a single press waits for the double
  press window (400 ms after its release) before it changes the page. A second press held 2 s is
  a long press. The wait applies only while the setting and the button are on.
- A short press leaves the QR screen; the token stays valid until its 2 minutes end. A double press
  shows a new token, which replaces the earlier one. Without a Wi-Fi address (access point mode,
  Ethernet boards have no BOOT button anyway) the double press shows nothing.
- The countdown shows `0:59` down to `0:00`.
- The QR encoder is in-house code (`lib/DisplayCore`, `QrCode`): version 2-M, alphanumeric mode,
  mask chosen with the penalty rules of ISO/IEC 18004. Its native tests compare every mask with
  matrices from an independent encoder; a decoder read its output during development.
- The route `GET /Q/<token>` is public: it answers 302 to `/` with the session cookie, or 302 to
  `/login` for an expired, used or unknown token. The token is compared in constant time, and a
  wrong one does not spend the right one.
- Security: anyone who sees the screen during the 60 s can open an admin session. The token is
  single-use and short-lived, so a photo of the screen is useless after 2 minutes or after one
  use. The setting can turn the feature off.

## Power history

The band between the values and the bottom line is an oscilloscope of real NUT data; it
replaces the load bar of 2026-12-08. The Eaton
Ellipse ECO reports neither `input.voltage` nor `input.frequency` (see the recorded registry
`test/test_record_replay/golden/eaton_ellipse_eco_650_vid0463_pidffff_issue112.registry.txt`), so
the trace uses `ups.realpower`, which moves with the load.

- One sample every 30 s, 127 samples in x 0–126: about one hour, newest on the right.
- Auto-scaled to the visible window with a minimum span of 20 W (about four steps of 5.2 W; 4 % with `ups.load`), drawn as a connected line over
  rows 40 (max) to 51 (min); a flat window draws on the middle row.
- The newest sample is a 5×5 target (outer square, dark 3×3 inside, centre pixel lit) at
  x 122–126, centred on its row; the line stops at x 122. A vertical line at x 124 joins the
  target to row 54, just above `PWR`, to show that the curve is the power.
- Baseline on row 53, one pixel every 2; a tick on row 52 every 20 columns (10 minutes),
  counted from the newest sample. Row 55 stays dark above the bottom line; row 54 is lit only
  by the drop line of the target.
- Kept in RAM only (127 samples of 2 bytes); empty after a reboot (the line starts from the right).
- On battery the screen changes to the on-battery layout; sampling continues.
- When the UPS does not report `ups.realpower`, `ups.load` is used instead; with neither, a plain
  separator line is drawn.
- On the Ellipse ECO, `ups.realpower` is probably not a measurement. The recorded registry has
  no `ups.power` and no `ups.realpower.nominal`. When the UPS does not report the active power,
  `mge-hid` estimates it as `ups.load × ups.power.nominal × 0.8` (`eaton_compute_realpower_fun`),
  and the firmware reproduces that estimate. The trace then has the shape of the load, in steps
  of about 5.2 W. A reading on the board on 2026-12-09 confirmed it: 94 W at 18 % and 99 W at
  19 % of load.

## Screen selection and refresh

Priority, highest first: OTA › boot › SETUP AP › LB › OB › DATA-STALE › OL CHRG › OL. Wi-Fi lost is
a variant of the main screen, not a separate screen.

- Values are read every second; the frame is sent over I²C only when it differs from the last one.
- A change of `ups.status` switches the screen at once, with no transition, and returns from a
  secondary screen to the main screen.
- After a secondary screen is chosen, the web UI setting "After a page change" decides what
  follows: back to the main screen after 30 s (default) or 5 min without a press, stay on the
  screen until the next press, or a carousel that shows every enabled screen for 10 s in turn.
  An alert takes over in every case.

## BOOT button

- Short press (debounced, released before 2 s): next enabled screen, Main › Network › NUT ›
  System › VU meter › Energy flow › NUT terminal › Game of Life › Main.
- Double short press (second press within about 400 ms): shows the admin access QR code.
- The button is read every 5 ms in a task of its own, which queues each level change with its
  time: the display loop runs every 50 ms or more and a frame write blocks it for tens of ms, so
  a loop that read the level itself missed the gap of a quick double press.
- Long press (held 2 s): starts or ends the night mode. With the schedule on, the long press
  holds until the next start or end of the scheduled night.
- When the display is off, a short press turns it on and does not change the page. During the
  night mode this ends the night until the next start or end of the schedule, as a long press does.

## Night mode

- The night mode either turns the display off or keeps it on at brightness level 1, as set in
  the web UI. At level 1 it shows the night clock instead of the main screen.
- During the night mode an alert (OB, LB, DATA-STALE, SETUP AP, OTA) shows at once at the normal
  brightness; the night mode returns when the alert clears.
- The optional schedule starts the night mode at a local time and ends it at another, in the
  time zone of the board; the window may cross midnight. Without the time (no NTP
  synchronization yet) the schedule does nothing.
- The button never sends a command to the UPS.

## Burn-in protection

- Always on, low brightness by default (level 2 of 5).
- Pixel shift: the whole frame moves by one pixel every 60 s through four positions,
  (0,0) › (1,0) › (1,1) › (0,1). It applies to every screen, including a secondary screen left
  on.
- The header separator is dashed and moving, so no line stays lit all the time.
- The night clock jumps to a new place every minute.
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
| After a page change | back after 30 s, back after 5 min, stay, carousel (10 s per screen) | back after 30 s |
| Admin access QR code | on / off | on |
| Secondary screens | one switch per screen (Network, NUT, System, VU meter, Energy flow, NUT terminal, Game of Life) | all on |

Each switch of a secondary screen shows a thumbnail of that screen next to it (a static picture
of the mockup), so that the user sees what it enables.

## Data needed by the extensions of 2026-12-09

| Data | Source | Status |
|---|---|---|
| Local time | `sys.clock_min` | exists |
| Power history, 127 samples every 30 s, full width | `PowerHistory` | exists, new rows and x origin |
| RSSI history, 87 samples every 10 s | `net.rssi_dbm` | new buffer |
| Chip temperature history, 69 samples every minute | `sys.chip_temp_c` | new buffer |
| NUT sessions: peer IP and connection time | `NUTServer` keeps the peer IP per slot | connection time new; both to expose through the display state |
| NUT request counter and requests per minute, 87 samples | `NUTServer` | new |
| Last six NUT requests and replies | `NUTServer` | new ring buffer |
| Peak power of the last minute | display sampler | new |
| Full scale of the VU meter | `ups.realpower.nominal` | exists when the UPS reports it |
| Admin access token, its time and its use | web server | new route and token store |

## Implementation notes

- Module boundaries follow ADR 0010: the choice of screen, the layouts and the history buffer are
  hardware-free units drawing into a 128×64 1-bit buffer, tested natively (for example, golden
  frames compared pixel by pixel); the I²C driver and the GPIO 0 reader are thin adapters.
- The display reads the same UPS state as the NUT server and the web UI through the existing
  consumer-facing interface; it does not talk to the USB layer.
