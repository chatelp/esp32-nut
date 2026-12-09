---
type: reference
title: "Supported UPS units"
description: "Lists the UPS models and protocol families that NUTshell drives over USB, with the known quirks of each family."
tags: [user, ups, compatibility]
---

# Supported UPS units

This document lists the UPS units known to work with NUTshell. The list comes from the upstream project esp32-nut, where most models were tested; issue links point to its tracker.

The firmware uses the official Network UPS Tools (NUT) HID mappings and supports multiple vendors automatically:

<details>
<summary><b>Eaton</b> (Click to expand tested models)</summary>

- Eaton 3S series
- Eaton 5P 1U
- Eaton Ellipse PRO 650, Ellipse ECO 650
- MGE Protection Center
</details>

<details>
<summary><b>APC</b> (Click to expand tested models)</summary>

- APC Back-UPS CS 500
- APC BackUPS Pro 900
- APC Back-UPS Pro BN1050M, BGM2200
- APC Back-UPS XS 700U, XS 1500M
- APC Back-UPS BX750MI, BX1200MI
- APC Back-UPS BXR1200MI
- APC Back-UPS ES 600M1, ES 700G
- APC Smart-UPS 750, 750L, 1000L

**Back-UPS BX series:** the APC firmware of these models stops answering USB requests at irregular intervals, often several times an hour (NUT on Linux is affected too). The board recovers on its own a few seconds after each lockup, and the UPS status keeps updating until then. NUT clients may still see the data as stale for a few seconds. Sometimes the UPS also stops sending its status and keeps answering with frozen values until it is unplugged: after 15 seconds the board marks the data as stale and restarts, which frees the UPS. The newer BXR series is not affected. ([#60](https://github.com/maverick1982/esp32-nut/issues/60), [#138](https://github.com/maverick1982/esp32-nut/issues/138))

**Smart-UPS:** a USB request sometimes stays stuck. Since v1.14.0 the board switches its USB port off and on instead of restarting: the UPS comes back in a few seconds while the network, the web UI and the NUT server stay up. ([#78](https://github.com/maverick1982/esp32-nut/issues/78), [#120](https://github.com/maverick1982/esp32-nut/issues/120))
</details>

<details>
<summary><b>CyberPower</b> (Click to expand tested models)</summary>

- CyberPower UT650EG, UT850EG
- CyberPower CP 1350C / CP1350AVRLCD
- CyberPower CP1500AVRLCDa
- CyberPower CP900EPFCLCD, CP1500EPFCLCD, CP1600EPFCLCD
- CyberPower CP2000EIPFCRM2U
- CyberPower CP1500PFCLCDa
- CyberPower CP1500PFCRM2U
- CyberPower SL700U
</details>

<details>
<summary><b>Powercom</b> (Click to expand tested models)</summary>

- Powercom SPD-750U
</details>

<details>
<summary><b>Legrand</b> (Click to expand tested models)</summary>

- Legrand Keor PDU 800
</details>

<details>
<summary><b>Powerwalker</b> (Click to expand tested models)</summary>

- Powerwalker VI 2200 SHL
</details>

<details>
<summary><b>Vertiv / Liebert / Belkin</b> (Click to expand tested models)</summary>

- Vertiv Edge 750 VA (`10af:0002`)
- Liebert GXT3, GXT4, PowerSure PSA, PST / PSI5, PSI 1440 (`10af:0008`, `0000`, `0001`, `0002`, `0004`) (untested)
- Belkin units listed by NUT's `belkin-hid` (`050d`) (untested)

These models use the NUT `belkin-hid` mappings, which correct the broken voltage and frequency exponents of the Liebert descriptors. The Vertiv Edge 750 VA is tested on an ESP32-S3: it answers one report with more bytes than its descriptor declares, which crashed the ESP-IDF USB host, so the firmware asks it for at least 8 bytes per GET_REPORT, as NUT does. The Vertiv GXT5 (`10af:1000`) and the other Belkin and Liebert products stay with the generic driver, as in NUT.

`battery.capacity` is the UPS's rated power in VA (`UPS.Flow.ConfigApparentPower`), not a battery capacity in Ah, as with NUT's `belkin-hid`. These units don't report `ups.power.nominal`, so the board can't estimate `ups.realpower` on its own: add `ups.realpower.nominal` (W, the rating on the label) as a custom variable in the **NUT Server** tab, or `ups.power.nominal` (VA, e.g. 750) for load × VA × 0.6.
</details>

<details>
<summary><b>EcoFlow</b> (Click to expand untested / community-contributed models)</summary>

- EcoFlow River 3 Plus
- EcoFlow Delta 3 Plus

**Untested / community-contributed.** These models are recognized by the driver but have not been validated on real hardware yet.
</details>

<details>
<summary><b>WalleCube</b> (Click to expand tested models)</summary>

- WalleCube Smart UPS W150
</details>

<br>

- **Generic / Other Brands**: If a UPS brand is not recognized, the system falls back to a generic driver that reads the standard USB HID values (battery charge and runtime, load, voltages, status). Brand-specific values may be missing. In that case, or to report a bug on an existing driver, use the **Export USB Diagnostics** button in the Web UI (System Logs tab) to download a diagnostic file (`usb_diagnostics.json`) and attach it when opening an issue on GitHub.

> [!TIP]
> **Is your UPS working but not in the list?** Let us know with the [UPS Compatibility Report](https://github.com/chatelp/esp32-nut/issues/new?template=ups_report.yml) form: it is added to the tested models. Attaching the `usb_diagnostics.json` file helps us check future releases against your model.

## Q\* UPS units (Megatec/Q1, `nutdrv_qx`)

Some UPS units show up on USB as HID devices but send their data with a protocol of the Megatec/Q1 family: NUT drives them with `nutdrv_qx` instead of `usbhid-ups`. The board recognizes them by their USB ID, as NUT does, and uses the same protocols.

<details>
<summary><b>Q* UPS units</b> (Click to expand tested models)</summary>

- VIDA Armour 1200VA (Protocol `hunnox`, novendor on)
- IPPON (Protocol `innovatae`)
- Legrand KEOR SP 600 VA (Protocol `mustek`)
- Cleanline Evolution 1000 (Protocol `mustek`)
- Powerwalker VI 600 SW (Protocol `mustek`)
</details>

- **Supported**: UPS units that NUT handles with the `krauler`, `fabula`, `hunnox` or `cypress` USB subdriver: units with USB ID `0001:0000` (for example Krauler, Fideltronik/MEC LUPUS, Hunnox and other units whose USB product name is `MEC0003`) and units with the Cypress USB bridge (for example the Voltronic Power units with USB ID `0665:5161`, sold as Legrand KEOR SP, IPPON and other brands, Phoenixtec Innova, Unitek Alpha 1200Sx). Protocols: `megatec`, `megatec/old`, `mustek`, `zinto`, `hunnox`, `innovatae` and `q1`.
- **Settings**: if your UPS needs `protocol` or `novendor` in NUT's `ups.conf`, set them in **Board Settings** > **Q\* UPS driver** (see [More Settings](web-ui.md#more-settings)). `langid_fix` is applied by itself when the UPS needs it.
- **Not supported yet**: Q\* UPS units with other USB adapters (`phoenix`, `ippon`, `sgs`, … in NUT, for example Mustek Powermust `06da:0003` and GE EP series). The board recognizes them and the Web UI says they are not supported yet.

> [!NOTE]
> UPS units with a USB-to-serial adapter (USB CDC, CH340, …) or a proprietary protocol are not supported yet. A UPS with a USB CDC-ACM port or an XR21V1410 bridge (`04e2:1410`, for example the APC SRV2KI-E) is recognized: the Web UI says it is not supported yet, the System Log shows its USB interfaces, and the USB Diagnostics export has a `serial` section. No UPS protocol runs on it yet ([ADR 0014](../adr/0014-usb-serial-transport.md)).
