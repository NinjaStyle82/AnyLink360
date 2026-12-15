# AnyLink 360 v4.1 — Compatibility and known limitations

This page lists what is confirmed, what was added in v4.1, and what is still waiting for more console tests. If something is not listed as confirmed, test it and send the log.

## Confirmed on real consoles

| Area | Status | Notes |
|---|---|---|
| RGH / JTAG / RGH3 | Supported | AnyLink 360 RGH plugin. |
| ABadAvatar + XeUnshackle | Supported | Use the XeUnshackle plugin. |
| Peer Pressure + pploader | Reported working | Community test. Load AnyLink 360 through pploader. |
| Xbox 360 Slim with **no internal HDD**, manual install on **Usb0:** | Reported working | Plugin, Manager and launch.ini on USB. CSR 4.0 dongle, Bluetooth ready, aftermarket PS4 controller working. |
| CSR 4.0 / clone Bluetooth dongles (`0A12:0001`) | Improved in v4.1 | Cold-boot recovery: if the USB reset does not re-enumerate the dongle, AnyLink closes the old node and retries. |
| TP-Link UB500 / UB500 Plus / UB600 (`2357:0604`, RTL8761BU) | Improved in v4.1 | Firmware files already included. BLE now uses Extended Scan so the RTL8761BU does not fall into the legacy-scan timeout. |
| Xbox 360 wireless receiver / wired controller | Supported | Native Xbox 360 controller path. |

## Added or improved in v4.1 (please confirm on your hardware)

- **8BitDo Pro 3 / Bluetooth auto-reconnect:** `config.ini` and Link Keys are now read through the Xbox NT filesystem even when the drive letter is not mounted yet. This is the fix for issue #42 and for controllers that paired correctly but did not reconnect after a reboot.
- **Flydigi Vader 4 Pro (#38):**
  - DInput / 2.4 GHz receiver: AnyLink claims the vendor HID interface 2 instead of the configuration interface and decodes the 32-byte Flydigi report, including Home/Guide.
  - Bluetooth: BLE report-map decoding plus a 15-byte Flydigi fallback and Home from byte 12.
  - Switch mode: full Switch Pro USB handshake and retry until the controller reports the 0x30 full-mode report.
- **Flydigi Direwolf 4 (#40):** same DInput/receiver path. If your Direwolf only exposes native XInput and has no vendor HID interface, switch it to DInput mode; that is the mode the controller manufacturer also recommends for Xbox 360.
- **OG Xbox (original Xbox games, title `0xFFFE07D2`):** AnyLink now uses the XeFu/Xbox-classic input path: it stops hooking `XamInputGetState` for that title and serves the virtual contexts `0x10000005..0x10000007` used by the emulator, in addition to its normal kernel `XInputdReadState` hook.
- **Razer Wolverine V2 on kernel 17349 (#34):** the AmpJack GIP bridge now has a direct mode when the kernel does not have the 17559 Usbd DPC address. It also avoids the 17559-only boot rescan, so plug the controller after the dashboard has started for the first test.
- **Kernel 17511 (#42 log):** added to the supported build list together with the config-storage fix.
- **t240.xex / 240p Dream 3.1:** AnyLink keeps its base at `0x91D00000` (no overlap with `t240.xex` at `0x81E00000` or `hidmouse.xex` at `0x81F00000`). When `t240.xex` is loaded, AnyLink skips its HUD/VdSwap hook; when `hidmouse.xex` is loaded, AnyLink leaves mouse and keyboard capture to the native HID path. See the [t240 / 240p Dream project](https://github.com/Tupapa2712/xbox360-240p-plugin).
- **Several BLE controllers:** BLE is on by default, advertising/scan-response data is merged so a name that arrives in a second packet is not lost, and Flydigi/Vader names are accepted for automatic connection.
- **AIC8800D80 combo Bluetooth + Wi-Fi adapter (`368B:8D81`):** USB matching now accepts the HCI interface on any interface number of a composite device. This is experimental; that combo adapter needs a different firmware/driver path and is not part of the Realtek RTL8761BU firmware family.

## Known limitations

- **Long-press RB to exit Aurora to the stock dashboard and long-press PS/Guide to power off** can be registered as a simple press when the controller is going through AnyLink. Use the original Xbox 360 controller for those two system actions for now.
- Some low-cost Bluetooth dongles still need to be unplugged and plugged in again after the console starts. v4.1 adds cold-boot recovery, but it cannot fix every clone's USB power-up behavior.
- **Flydigi in native XInput mode:** some models/dongles expose only `045E:028E` with no vendor HID interface. Those units need DInput mode on Xbox 360. The v4.1 Flydigi path uses the vendor HID interface when the controller exposes it.
- **t240.xex / 240p Dream controller registration:** the compatibility mode now skips the HUD hook and leaves the mouse plugin alone. If a controller is still not detected when 240p is active, send `AnyLink360.log` and the exact t240/240p Dream version.
- The Xbox 360's native XInput stack can be too old for some newer Xbox-mode controllers. This is a console-side limitation, not something a Bluetooth firmware file can solve.

## Why the firmware tool is not a 100% compatibility guarantee

The installer and Manager already include a Bluetooth firmware loader for supported Realtek/Broadcom chipsets. It does **not** make every dongle or controller compatible, because:

1. **Firmware only applies to supported radios.** A chipset or firmware revision that is not in the database has nothing to upload.
2. **It cannot add a controller protocol.** Flydigi, Direwolf, Switch, PS4 and Xbox controllers need HID/GIP/BLE protocol handling in the plugin; their radio firmware is not what makes the buttons work.
3. **AIC8800D80 and other combo adapters** use a different Bluetooth/Wi-Fi architecture and are not covered by the RTL8761BU files.
4. **2.4 GHz dongles do not use Bluetooth firmware.** They need a USB HID profile and pairing mode support.
5. **CSR 4.0 clones use ROM firmware** and cannot be reflashed by the tool; they need correct cold-boot timing and recovery.
6. **The controller must be in the right mode** (DInput / XInput / Switch / 2.4 GHz / BLE) and in pairing mode.
7. **USB enumeration and storage timing matter.** The installer copies files, but if the console has no HDD or the drive letter is not mounted at boot, the plugin must use the NT path; v4.1 now does this for `config.ini`.
8. **Other plugins can still conflict.** Remove or disable other controller/Bluetooth/USB-audio plugins and put AnyLink first in `launch.ini` for the cleanest test.

No installer can guarantee 100% compatibility with every controller and every dongle. v4.1 fixes the reported models and adds diagnostics, but each new proprietary device must be checked on a real console.

## Reporting a problem

Open an issue with:

- The controller/dongle exact model and USB ID (`VID:PID`) if known.
- Console model, exploit (RGH/JTAG/RGH3, ABadAvatar/XeUnshackle, Peer Pressure/pploader).
- Kernel build and whether the console has an internal HDD.
- `Hdd1:\Apps\AnyLink 360\AnyLink360.log` or `Usb0:\Apps\AnyLink 360\AnyLink360.log`.
- `manager.log` if the problem is in the Manager.
- For t240/240p Dream: t240 version and whether `hidmouse.xex` is loaded.
