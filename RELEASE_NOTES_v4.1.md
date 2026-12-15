# AnyLink 360 v4.1

**Use almost any controller, headset, or keyboard and mouse on your Xbox 360 — wired or wireless.**

Supports **RGH / JTAG / RGH3**, **ABadAvatar + XeUnshackle**, and **Peer Pressure + pploader**.

> **Bluetooth is optional.** You only need a USB Bluetooth adapter for Bluetooth controllers, headsets or speakers. It is normal for Bluetooth to show as off when no adapter is connected.

## What's new in v4.1

- **Bluetooth cold-boot and BLE stability**
  - CSR 4.0 / clone dongles now recover when the USB reset does not re-enumerate them: AnyLink closes the old node and retries.
  - TP-Link **UB500 / UB500 Plus / UB600** use BLE Extended Scan, avoiding the RTL8761BU legacy-scan timeout.
  - BLE is enabled by default, and advertising/scan-response data is merged so a name that arrives in a separate packet is not lost.
- **8BitDo Pro 3 and Bluetooth reconnect (issue #42)**
  - `config.ini` and Link Keys are now read through the Xbox NT filesystem even when the drive letter is not mounted yet.
  - Controllers that paired successfully now keep their Link Key and reconnect after a reboot.
- **Flydigi Vader 4 Pro (issue #38) and Direwolf (issue #40)**
  - DInput / 2.4 GHz receiver: AnyLink claims the vendor HID interface 2, decodes the Flydigi report and adds Home/Guide.
  - Bluetooth: BLE report-map decoding, Flydigi fallback and Home from byte 12.
  - Switch mode: full Switch Pro USB handshake with retry until the controller reports the 0x30 full-mode report.
  - If a Flydigi unit only exposes native XInput (no vendor HID interface), use **DInput mode** on Xbox 360.
- **OG Xbox / original Xbox games**
  - Added a title-specific XeFu input path for `0xFFFE07D2`: AnyLink stops hooking `XamInputGetState` there and serves the emulator's virtual contexts `0x10000005..0x10000007`.
- **t240.xex / 240p Dream 3.1**
  - AnyLink keeps its base at `0x91D00000`, separate from `t240.xex` and `hidmouse.xex`.
  - When `t240.xex` is loaded, AnyLink skips its HUD/VdSwap hook.
  - When `hidmouse.xex` is loaded, AnyLink leaves mouse and keyboard capture to the native HID path.
  - Project: [t240.xex / 240p Dream](https://github.com/Tupapa2712/xbox360-240p-plugin).
- **Razer Wolverine V2 on kernel 17349 (issue #34)**
  - The AmpJack GIP bridge now uses a direct USBD mode on kernels without the 17559 Usbd DPC address.
  - Reconnect the controller after the dashboard starts for the first test.
- **Kernel 17511**
  - Added to the supported build list.
- **No internal HDD / USB-only install**
  - Community test on an **Xbox 360 Slim with no hard disk**: plugin, Manager and `launch.ini` on **`Usb0:`**, CSR 4.0 dongle, Bluetooth ready, aftermarket PS4 controller working.
- **Peer Pressure + pploader**
  - Reported working through pploader.
- **Other fixes**
  - Better Bluetooth recovery, storage-path handling, and small installer/Manager fixes.

## Confirmed by testers

- Xbox 360 Slim with **no internal HDD**, manual install on `Usb0:`.
- **CSR 4.0** Bluetooth dongle, Bluetooth ready, **aftermarket PS4 controller** working.
- **Peer Pressure** with **pploader** (community report).

The other new device fixes (Flydigi, 8BitDo Pro 3 reconnect, Razer 17349, OG Xbox, t240/240p Dream, UB500 Plus) are included in this build but still need confirmation on each user's hardware. Please send logs after testing.

## Why the firmware tool does not guarantee 100% compatibility

The installer includes firmware files and a Bluetooth firmware tool for supported chipsets. It is not a universal compatibility guarantee:

- Firmware only helps radios whose chipset and firmware revision are in the database.
- It cannot add a controller protocol. Flydigi, Direwolf, Switch, PS4 and Xbox controllers need protocol support in AnyLink.
- AIC8800D80 and other combo Bluetooth + Wi-Fi adapters use a different architecture and are not covered by the RTL8761BU files.
- 2.4 GHz controller dongles do not use Bluetooth firmware; they need a USB HID profile.
- CSR 4.0 clones use ROM firmware and cannot be reflashed by the tool.
- The controller must be in the correct mode (DInput / XInput / Switch / 2.4 GHz / BLE) and in pairing mode.
- Other plugins and cold-boot USB timing can still affect detection.

No installer can guarantee 100% compatibility with every controller and every dongle. v4.1 fixes the reported models and adds diagnostics. See `COMPATIBILITY.md` for the detailed list.

## How to install

1. Download **`AnyLink360_Installer.exe`** from this release.
2. Run it on Windows.
3. Connect to your Xbox by **FTP** (default) or plug the Xbox hard drive into your PC.
4. Choose **RGH / JTAG / RGH3** or **ABadAvatar + XeUnshackle**.
5. Follow the steps, then reboot the Xbox.
6. Open **AnyLink 360 Manager** from Aurora.

### No internal HDD?

Use the manual install from the README:

- Copy `AnyLink360_RGH.xex` (or the XeUnshackle variant) to `Usb0:\AnyLink360.xex`.
- Extract `AnyLink360_Manager_v4.1.zip` to `Usb0:\`.
- Put `plugin1 = Usb0:\AnyLink360.xex` in `launch.ini` on the USB, remove other plugins and reboot.
- The Windows installer currently targets the internal HDD; for a USB-only console use the manual steps.

### Peer Pressure

Load AnyLink 360 through **pploader**. Keep the plugin, Manager and `launch.ini` on the same USB root if possible.

### Manual update

Replace the old plugin and extract **`AnyLink360_Manager_v4.1.zip`** to `Hdd1:\` (or `Usb0:\`).

## Files in this release

- `AnyLink360_Installer.exe` — the easy installer for Windows.
- `AnyLink360_RGH.xex` — plugin for RGH / JTAG / RGH3.
- `AnyLink360_RGH_JTAG.xex` — same build as the RGH plugin (kept for compatibility).
- `AnyLink360_XeUnshackle.xex` — plugin for ABadAvatar + XeUnshackle.
- `AnyLink360_Manager_v4.1.zip` — the Manager, cover art and presets for manual installation.
- `README.md`, `README_INSTALL.txt` and `COMPATIBILITY.md` — install and compatibility notes.

## Important notes and known limitations

- **Update the plugin and the Manager together.** v4.1 uses IPC v4.1 and is not compatible with mixed v4.0/v4.1 installs. The installer updates both; for a manual update replace the plugin and use `AnyLink360_Manager_v4.1.zip`.
- **Long-press RB to exit Aurora** to the stock dashboard and **long-press PS/Guide to power off** can be registered as a simple press when using a controller through AnyLink. Use the original Xbox 360 controller for those two system actions for now.
- Keep the plugin and Manager on the same storage root. USB0 works, but use the manual install and put AnyLink first in `launch.ini`.
- On **ABadAvatar + XeUnshackle**, `launch.ini` must be saved on the exploit USB drive (`Usb0:`).
- Remove or disable older controller, Bluetooth and USB audio plugins (`UsbdSecPatch`, `HIDDriver`, `BT360.xex`, `xw.xex`, `xa.xex`) and put AnyLink first. The installer does this for you.
- If a Bluetooth adapter is not found at startup, unplug it and plug it back in after the Xbox has started.
- If a controller is not detected while 240p is active, send `AnyLink360.log`, the t240 version and whether `hidmouse.xex` is loaded.

## Feedback

If something still does not work, open an issue here: https://github.com/Tupapa2712/AnyLink360/issues

Please add **`Hdd1:\Apps\AnyLink 360\AnyLink360.log`** (or `Usb0:\...`), and **`manager.log`** if the problem is in the Manager. For controller/dongle issues, include the exact model and `VID:PID` if known.

## Support

If AnyLink 360 helped you, you can support future updates on Ko-fi:

☕ **https://ko-fi.com/tupapa2712**

## Credits and thanks

- **[t240.xex / 240p Dream](https://github.com/Tupapa2712/xbox360-240p-plugin)**, **AmpJack** (`Roasted-Codes`), **UsbdSecPatch** (`InvoxiPlayGames`), **XInputCapsPatch** (`dispew`), **hiddriver360** (`EinTim23`), and **linux-firmware** for Bluetooth firmware.
- **Peer Pressure** (`grimdoomer`) and **pploader** for the softmod/plugin-loader path.
- **sebastian09781 (Blue360)**, **TommyNps (bt360-main_clone_fix)**, and everyone on Reddit and GitHub who tested builds and shared logs.

**Disclaimer:** Tested on real Xbox 360 consoles, but every setup is different. Use at your own risk.
