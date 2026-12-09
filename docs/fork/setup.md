---
type: reference
title: "Setup guide"
description: "Describes the steps from the bare board to a working NUT server: soldering, flashing, first boot, wiring and client configuration."
tags: [fork, setup, flashing, nut, home-assistant]
---

# Setup guide

This document describes the installation of the firmware on the [reference hardware](hardware.md).
The upstream README remains the authoritative description of the firmware itself.

## 1. Prepare the board

1. Bridge the `USB-OTG` pads on the underside with a drop of solder.
2. Optionally bridge the `RGB` pads to enable the status LED.
3. Fit the board in the case and connect the antenna.

## 2. Flash the firmware

### Option A: NUTshell web installer (released image, from v2.0.0)

1. Open <https://chatelp.github.io/nutshell/> in Chrome or Edge (Web Serial).
2. Connect the **COM** port to the computer with a data-capable USB-C cable.
3. Choose the generic ESP32-S3 image and click Install.
4. If the installer stops with "Failed to initialize", hold **BOOT** while clicking Install (or while
   plugging in the cable) and release it once the installer connects.

If the COM port does not appear on macOS, the CH343P driver is missing: install the WCH CH34x
driver, or flash through the **USB** (native) port while holding BOOT, which needs no driver.

### Option B: fork image built from source

See [development](development.md). The output `.pio/build/esp32-s3-standard/` contains the images;
after the first install, later updates go through the Web UI (Firmware OTA tab).

## 3. First boot

1. The board opens the access point `NUTshell_Config` (password `12345678`).
2. Join it; the captive portal opens, otherwise browse to `http://192.168.4.1`.
3. In the Network tab, enter the Wi-Fi credentials and press **Initialize Connection**.
4. The board restarts on the LAN as `nutshell-xxxxxx` (see the router's DHCP table). Reserve its
   IP address in the router.
5. Open its address and create the Web UI credentials immediately: the first visitor becomes
   administrator.
6. In the **NUT Server** tab, set NUT credentials (needed by `upsmon` and for UPS commands).

Recovery: a double reset (power off and on within 3 seconds) reopens the access point.

## 4. Wiring

| Board port | Connected to |
|---|---|
| **USB** (native) | UPS USB-B port, through the USB-C to USB-B cable |
| **COM** | 5 V charger on a battery-backed outlet of the UPS |

Do not swap the ports: only the native port can act as USB host.

The optional OLED status display is wired to the header row next to the native port; see
[OLED status display: hardware, wiring and use](oled-display-assembly.md).

## 5. NUT clients

All clients use host `<board IP>`, port `3493`, UPS name `ups` (default, configurable in the NUT
Server tab).

### Home Assistant

Settings → Devices & services → Add integration → **Network UPS Tools (NUT)**. Enter the host and
port; credentials are optional for reading and required for UPS commands.

### Linux / Proxmox (`upsmon`)

Install NUT (`apt install nut-client`), set `MODE=netclient` in `/etc/nut/nut.conf`, then in
`/etc/nut/upsmon.conf`:

```
MONITOR ups@<board IP> 1 <nut user> <nut password> secondary
```

Check with `upsc ups@<board IP>`.

### macOS / Windows

- macOS: `brew install nut`, then the same `upsmon.conf` `MONITOR` line as on Linux.
- Windows: a NUT client such as WinNUT-Client, pointed at the same host, port and UPS name.

## 6. Verification checklist

- [ ] `upsc ups@<board IP>` lists `ups.status: OL` and the Eaton variables.
- [ ] Home Assistant shows the UPS entities.
- [ ] Unplugging the UPS from the mains switches `ups.status` to `OB` on every client.
- [ ] The board stays online during the outage (charger on a battery-backed outlet).
