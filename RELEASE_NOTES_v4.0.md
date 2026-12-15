# AnyLink 360 v4.0

**Use almost any controller, headset, or keyboard and mouse on your Xbox 360 — wired or wireless.**

Supports **RGH / JTAG / RGH3** and **ABadAvatar + XeUnshackle**.

> **Bluetooth is optional.** You only need a USB Bluetooth adapter for Bluetooth controllers, headsets or speakers. It is normal for Bluetooth to show as off when no adapter is connected.

## What's new in v4.0

- **PS3 controllers now work over Bluetooth.** With your Bluetooth adapter connected, plug the PS3 controller into the Xbox with a USB cable once. Wait a few seconds, unplug it, then press the PS button. Use the same Bluetooth adapter you will play with. If you use two adapters, do this once for each one.
- **Nintendo Switch Pro Controller now works properly over Bluetooth.**
- **Xbox One / Series controllers:** new **Vibration** (0–100%) and **Trigger Vibration** (Impulse Triggers on/off) options in the Manager.
- **Better Bluetooth audio:** smoother sound on low-cost adapters, and the audio no longer stops after a while.
- **Better Bluetooth controllers:** controllers are now found and connected more reliably, including PS3 and Switch Pro.
- **Fixed freezes** when a Bluetooth controller and a Bluetooth audio device are used at the same time.
- **Fixed black screens** when entering or leaving a game while using Bluetooth audio.
- **ABadAvatar:** games and apps no longer disappear from Aurora after closing the Manager.
- **Fixed problems with headsets**, USB audio devices and some controllers.
- **Fixed Manager and installer problems**, such as "plugin not detected", missing log files and install errors.

## How to install

1. Download **`AnyLink360_Installer.exe`** from this release.
2. Run it on Windows.
3. Connect to your Xbox by **FTP** (default) or plug the Xbox hard drive into your PC.
4. Choose **RGH / JTAG / RGH3** or **ABadAvatar + XeUnshackle**.
5. Follow the steps, then reboot the Xbox.
6. Open **AnyLink 360 Manager** from Aurora.

If you prefer to install by hand, see the **README**. For a manual update, replace the old plugin and extract **`AnyLink360_Manager_v4.0.zip`** to `Hdd1:\`.

## Files in this release

- `AnyLink360_Installer.exe` — the easy installer for Windows.
- `AnyLink360_RGH.xex` — plugin for RGH / JTAG / RGH3.
- `AnyLink360_RGH_JTAG.xex` — same build as the RGH plugin (kept for compatibility).
- `AnyLink360_XeUnshackle.xex` — plugin for ABadAvatar + XeUnshackle.
- `AnyLink360_Manager_v4.0.zip` — the Manager, cover art and presets for manual installation.

## Important notes

- Keep the plugin and Manager on the **internal hard drive** (`Hdd1:`). Running them from USB can cause crashes.
- On **ABadAvatar + XeUnshackle**, `launch.ini` must be saved on the **exploit USB drive** (`Usb0:`).
- Remove or disable older controller, Bluetooth and USB audio plugins (`UsbdSecPatch`, `HIDDriver`, `BT360.xex`, `xw.xex`, `xa.xex`). The installer does this for you.
- If a Bluetooth adapter is not found at startup, unplug it and plug it back in after the Xbox has started.

## Feedback

If something still does not work, open an issue here: https://github.com/Tupapa2712/AnyLink360/issues

Please add **`Hdd1:\Apps\AnyLink 360\AnyLink360.log`** and, if the problem is in the Manager, **`manager.log`**.

## Support

If AnyLink 360 helped you, you can support future updates on Ko-fi:

☕ **https://ko-fi.com/tupapa2712**

## Credits and thanks

- **AmpJack** (`Roasted-Codes`), **UsbdSecPatch** (`InvoxiPlayGames`), **XInputCapsPatch** (`dispew`), **hiddriver360** (`EinTim23`), and **linux-firmware** for Bluetooth firmware.
- **sebastian09781 (Blue360)**, **TommyNps (bt360-main_clone_fix)**, and everyone on Reddit and GitHub who tested builds and shared logs.

**Disclaimer:** Tested on real Xbox 360 consoles, but every setup is different. Use at your own risk.
