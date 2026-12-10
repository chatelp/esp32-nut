---
type: reference
title: "Web UI and settings"
description: "Describes the first boot, the Web UI login, the daily use with NUT clients and the settings of NUTshell."
tags: [user, web-ui, settings, nut]
---

# Web UI and settings

This document describes how to set up NUTshell after flashing it and the settings of its Web UI.

## Screenshots

| Overview | Commands |
| :---: | :---: |
| [![Overview](../images/ui-ups.png)](../images/ui-ups.png) | [![Commands](../images/ui-commands.png)](../images/ui-commands.png) |

| Variables | Network |
| :---: | :---: |
| [![Variables](../images/ui-settings.png)](../images/ui-settings.png) | [![Network](../images/ui-network.png)](../images/ui-network.png) |

| NUT Server | Hardware |
| :---: | :---: |
| [![NUT Server](../images/ui-nut.png)](../images/ui-nut.png) | [![Hardware](../images/ui-board.png)](../images/ui-board.png) |

| Access | Logs |
| :---: | :---: |
| [![Access](../images/ui-weblogin.png)](../images/ui-weblogin.png) | [![Logs](../images/ui-logs.png)](../images/ui-logs.png) |

| Firmware | Firmware upload |
| :---: | :---: |
| [![Firmware](../images/ui-firmware.png)](../images/ui-firmware.png) | [![Firmware upload](../images/ui-ota.png)](../images/ui-ota.png) |

## Pages

The sidebar groups the pages by subject:

- **UPS**: **Overview** (status, quick settings, Device panel and the full variable table),
  **Commands** (instant commands of the UPS) and **Variables** (writable UPS parameters).
- **Connectivity**: **Network** (Wi-Fi, Ethernet, hostname) and **NUT Server** (NUT credentials,
  UPS name, custom variables).
- **Device**: **Hardware** (status LED, automatic shutdown, time, UPS USB port, Q\* driver),
  **Display** (optional OLED status display) and **Access** (Web UI credentials and sessions).
- **Maintenance**: **Logs** (System Log, remote logging, USB diagnostics) and **Firmware**
  (installed version, update page, check for new releases, board restart).

### Overview

The Overview shows the UPS status, battery charge, load and real power, then the runtime, the
input and output voltages and the beeper state. Below them:

- **Quick settings**: the UPS beeper (on, off, mute), the low battery thresholds
  (`battery.charge.low`, `battery.runtime.low`), the automatic shutdown, the status display (on/off
  and brightness) and the status LED. Each one is the same setting as on its own page (Commands,
  Variables, Hardware, Display): a change on either page shows on the other, with the same checks,
  confirmations and messages. A quick setting is hidden when the UPS or the board does not have it.
- **Device**: network link and signal, address, firmware version and uptime, with the quick
  battery test (when the UPS has the command) and the board restart (same confirmation as on the
  Firmware page).
- **All variables**: the full table of the UPS variables, which can be folded.

## First boot and configuration

> [!NOTE]
> **ESP32-P4 (Ethernet):** there is no access point and no Wi-Fi setup. Plug in the network cable: without it the board has no network at all and just waits for the link (the serial log repeats `No Ethernet link for N s` every minute). With the cable, the board gets its address by DHCP and starts with the default NUT settings (no NUT credentials, UPS name `ups`): NUT clients can read the data, and to run commands from Home Assistant or `upscmd` set the NUT credentials in the **NUT Server** tab. Find it in your router as `nutshell-xxxxxx`, open its address in the browser and continue with the Web UI login below. If you lose the web credentials, a double reset (power the board off and on again within 3 seconds) opens a 10-minute window in which the Web UI lets you create new ones without the current password.

1. On first boot (or if no valid Wi-Fi configuration is saved), the ESP32 will create an Access Point named **`NUTshell_Config`** (Password: `12345678`).
   > **Note:** To manually force Access Point mode (e.g., to change Wi-Fi settings), plug in the ESP32 and unplug it within 3 seconds. On the next boot, the ESP32 will start in Access Point mode. (The AP no longer activates automatically upon signal loss). If the saved configuration is valid and no device stays connected to the access point for 10 minutes, the board restarts in normal mode by itself; while a device is connected it stays in Access Point mode.
2. Connect your phone or PC to this Wi-Fi network.
3. A captive portal should automatically open. If not, navigate to `http://192.168.4.1`.
4. Open the **Network** tab, type your Wi-Fi name and password in **Connection Setup** and press **Initialize Connection**. The board saves them and restarts on your network.
5. Find the board in your router as `nutshell-xxxxxx` and open its address in the browser.


## Web UI login

The Web UI is protected by a username and password.
- **Create the credentials right away**: after updating to this firmware (or after a full flash), the first visit to the Web UI from your LAN shows only the **Create credentials** form. Whoever creates them first becomes the administrator, so do it as soon as the update is done.
- **Rules**: username of 1-32 printable characters, password of 8-64 bytes (8-64 plain ASCII characters; accented letters and emoji take 2-4 bytes each). The password is stored as a salted PBKDF2-SHA256 hash, never in clear text.
- **Everything requires login**: every page and API, firmware OTA update included.
- **Session**: it ends after 30 minutes without requests (an open UI keeps polling, so it stays signed in while it is open) and at every reboot. Use the **Log out** button in the sidebar to sign out.
- **Remember me**: tick it when you sign in and the session lasts 30 days from your last visit, surviving reboots and firmware updates. At most 8 devices can be remembered: signing in on a 9th disconnects the oldest one.
- **Log out of all devices**: the sidebar button closes every session, remembered ones included.
- **Wrong passwords**: after 5 wrong passwords in a row, each further attempt has to wait 1 s, then 2, 4… up to 60 s. There is no permanent lockout, and NUT keeps running meanwhile.
- **Shutdown commands**: load and shutdown commands (`load.off`, `shutdown.*`, …) can be run from the **Commands** page after a confirmation, in Access Point mode too.
- **UPS variables**: the **Variables** page lists the UPS parameters you can change, with their current values. Parameters that switch outlets, bypass or ECO mode ask for a confirmation first. Values saved on the ESP32 (`ups.delay.*`, outlet names) have a **Reset to default** button.
- **Separate from NUT**: the Web UI credentials are independent of the NUT credentials (**NUT Server** page), which keep working as before for Home Assistant, PeaNUT, `upscmd`, etc.
- **Access Point mode** (double reset within 3 seconds): the Web UI is open without login, as before. It gives full access: credentials, NUT settings, OTA, UPS commands and settings. Keep the Access Point window short.
- **Admin access QR code** (boards with the optional status display): a double press of the BOOT button shows a one-use QR code that opens an admin session on a phone, without the password, for 2 minutes. Anyone in front of the display can use it; the **Display** page turns it off. See [OLED status display](../fork/oled-display-assembly.md).
- ⚠️ **Plain HTTP**: the Web UI is served over HTTP, so passwords travel unencrypted on the network. Use it on a trusted LAN and don't reuse a password you use elsewhere.
- **Change credentials**: open the **Access** page (sidebar, **Device** group), enter the current password and the new username/password. Saving signs out every other device; the current one stays signed in.
- **Forgotten password** (the **Forgot your password?** link under the sign-in form shows the steps for your board, ESP32-P4 included, which has no access point):
  1. Double reset within 3 seconds: the board starts as access point `NUTshell_Config` (password `12345678`).
  2. Connect to it, open the Web UI and go to the **Access** page.
  3. Set the new credentials with **Reset credentials** (no current password needed). All sessions are closed.
  4. Restart the board to go back to the home network (it also goes back by itself 10 minutes after the last device disconnects from the access point).
- ⚠️ **While in Access Point mode** the board is not on the home network, so NUT clients (Home Assistant, PeaNUT, …) cannot reach it. With a valid configuration the NUT server stays on, but only devices connected to the access point can reach it. Keep the recovery short.
- **Credentials are kept**: entering Access Point mode does not erase the Web UI credentials, and changing only the Wi-Fi settings keeps them too.

## Usage

- Once connected to your home network, the board gets an IP address from your DHCP server. The **Network** tab shows it; to always find the board at the same address, reserve one for its MAC address in the router.
- **Web Dashboard**: Navigate to the board's IP address in your browser to see real-time UPS stats (Battery level, Voltage, Load, etc.).
- **Chip temperature**: the sidebar shows the internal temperature of the ESP32-S3 or ESP32-P4 (**Chip**), not the ambient temperature, read every 30 seconds: green below 70 °C, amber from 70 °C, red from 85 °C. It is hidden while the board has no valid reading.
- **NUT Client**: Configure your Home Assistant or NAS to connect to the board's IP on port `3493`.
- **NUT credentials**: set them in the **NUT Server** tab, together with the UPS name. They apply at once, with no restart: connected NUT clients are disconnected and reconnect with the new settings. NUT clients need them to run commands and change settings (`upscmd`, `upsrw`, Home Assistant commands); reading the data works without them, as with NUT. They are optional: with no NUT credentials set, NUT clients can only read the data, and commands and setting changes are refused (`ERR ACCESS-DENIED`), as NUT does with no users in `upsd.users`. Username and password go together; leave Password empty to keep the current one, and use **Remove NUT credentials** to clear both.
- **UPS name**: NUT clients address the UPS by the **UPS Name** of the **NUT Server** page (default `ups`), not by its model, e.g. `upsc ups@192.168.1.50`.
- **Up to 8 NUT clients** can be connected at the same time. Beyond that a new connection is rejected, and the System Log shows which addresses hold the connections. A client that disappears without closing its connection frees its slot after about 90 seconds.
- **No fresh data**: when the UPS is not answering (disconnected, USB link being recovered), NUT clients get `ERR DATA-STALE`, as with NUT.


## More settings

- **Hostname** (**Network** tab): the name the board sends to your router, 1-32 letters, digits and hyphens. Empty means the default `nutshell-xxxxxx`. The board restarts to apply it. A board updated from esp32-nut changes its default name from `esp32-nut-xxxxxx` to `nutshell-xxxxxx`; a saved hostname is kept.
- **W5500 Ethernet module** (**Network** tab, ESP32-S3, off by default): the pins of a W5500 wired to the board and the link to use (Automatic, Ethernet, Wi-Fi), see [Ethernet with a W5500 module](boards.md#ethernet-with-a-w5500-module-esp32-s3). The board restarts to apply them.
- **Automatic shutdown** (**Hardware** page or Overview, off by default): when the UPS is on battery and reports low battery (`OB LB`), the board sends `shutdown.default` once, even with no NUT client connected, and not again until the UPS is back on line. The threshold is `battery.charge.low` / `battery.runtime.low` of the UPS (**Variables** page or Overview). Whether the UPS turns back on when power returns depends on the model.
- **Time** (**Hardware** page): NTP on by default (`pool.ntp.org`, UTC), with a time zone list with automatic daylight saving time. The time is only shown in the System Log and written in the syslog lines; without Internet access the board works as before. The sidebar shows the board time (**Time**, next to **Uptime**): green with the network time and a time zone other than UTC, amber with **not synced** or while the zone is still UTC (what a full erase leaves, so the times in the logs and the syslog lines are in UTC without a hint); click it to open these settings.
- **Status LED** (**Hardware** page or Overview, ESP32-S3): turn it off or choose its brightness.
- **Status display** (**Display** page, ESP32-S3, off by default): the optional OLED display, its pins, brightness, night mode and screens, see [OLED status display: hardware, wiring and use](../fork/oled-display-assembly.md).
- **Q\* UPS driver** (**Hardware** page, only with a [Q\* UPS](supported-ups.md#q-ups-units-megatecq1-nutdrv_qx) connected): the protocol the board detected, and the `protocol` and `novendor` options of NUT's `ups.conf`. Leave Protocol on **Automatic** unless NUT needs a specific one for your model: some protocols answer the same probe (`hunnox` is detected as `megatec`), as in NUT. Applied at once, with no restart.
- **Custom variables** (**NUT Server** tab): up to 16 values that NUT clients see in place of the UPS ones, or as extra variables. `ups.status`, `ups.status.*`, `device.type` and `driver.parameter.*` cannot be set, and a writable variable with a custom value becomes read-only. When the UPS does not measure the real power, `ups.realpower.nominal` (W, the rating on the label) gives the board an estimate of `ups.realpower` from the load, shown in the Real Power card (marked "≈ Estimated", with the formula) and to NUT clients; without it `ups.power.nominal` (VA) gives load × VA × 0.6. The estimate is right only if the UPS reports the load as a percentage of the watts; if it reports it as a percentage of the VA, the estimate is too high.
- **Remote logging** (**Logs** page, off by default): send the System Log to a syslog server over UDP, with server, port (default 514), format, facility, minimum level and rate limit. UDP syslog is not encrypted: anyone on the LAN can read the lines.
- **Automatic recovery**: when the UPS stops answering, the board recovers the USB link by itself: first the USB interface, then a power cycle of the USB port, then a restart (at once, then after 1, 5 and 15 minutes). After 4 restarts in a row without the UPS it stops restarting (degraded mode) and the yellow box at the top of the web UI says what to do.
