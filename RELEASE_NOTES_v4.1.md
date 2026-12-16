# AnyLink 360 v4.1
<img width="2720" height="1530" alt="AnyLink 360" src="https://github.com/user-attachments/assets/0f303d99-6baa-4a81-a53d-0f3ac74b238a" />

**Use almost any controller, headset, keyboard, or mouse on your Xbox 360.**

AnyLink 360 works on **RGH / JTAG / RGH3**, **ABadAvatar + XeUnshackle**, and **Peer Pressure + pploader (experimental)**.

> **Bluetooth is optional.** You only need a USB Bluetooth adapter for Bluetooth controllers, headsets, or speakers.

> **Peer Pressure + pploader is experimental. Use at your own risk.** Peer Pressure changes protected system areas of the console and hard drive security areas. A failed installation may need special hardware to recover the console. Peer Pressure does not officially support plugins loaded by DashLaunch, and loading AnyLink through pploader can make the console unstable or stop it from starting. **I am not responsible for a console that will not start, for NAND damage, or for data loss.**

## Basic features

- Wired, 2.4 GHz USB, and Bluetooth controllers (PS3, PS4, PS5, Xbox, Switch Pro, Flydigi, 8BitDo, GameSir, and most USB/Bluetooth pads).
- Bluetooth headsets and speakers, USB audio, and 3.5 mm headsets on Xbox One/Series controllers.
- USB keyboard and mouse in Aurora and in games.
- Works in the Xbox dashboard, Aurora, Xbox 360 games, and original Xbox (Xbox Classic) games, including vibration.
- **AnyLink 360 Manager**: controller test and remap, vibration, Bluetooth pairing, GitHub update, and Bluetooth firmware download.

## Before installing

- **Remove or disable other controller, Bluetooth, and USB audio plugins** (for example UsbdSecPatch, hiddriver, or other HID plugins). AnyLink includes what it needs.
- Keep the plugin and the Manager on the same drive.
- Bluetooth is optional. USB controllers and USB audio work without a Bluetooth adapter.

## Install with the Windows installer (recommended)

1. Download **`AnyLink360_Installer.exe`** from this release and run it on Windows.
2. Choose your console type:
   - **RGH / JTAG / RGH3**
   - **ABadAvatar + XeUnshackle**
   - **Peer Pressure + pploader (experimental)**
3. Choose **Install files source**:
   - **Local files included in this installer (offline)** — installs the files built into the `.exe`. No internet needed.
   - **Latest version from GitHub** — downloads the newest plugin and Manager. If there is no connection, it uses the included local files.
4. On the next screen choose how your Xbox storage is connected:
   - **Via FTP (network)** — enter the Xbox IP. Default user: `xbox`, password: `xbox`.
   - **Drive mounted on this PC** — select the Xbox internal hard drive.
5. Follow the on-screen steps. When it finishes, **restart the Xbox**.
6. Open **Aurora → AnyLink 360 Manager**. A green banner means the plugin is active.

Notes:
- The Windows installer is made for consoles with an internal hard drive (`Hdd1:`). For a console with **no internal hard drive**, use the manual install below.
- For **Peer Pressure**, do not edit `launch.ini`. The installer updates `pploader.ini`. Peer Pressure and pploader must already be installed.

## Manual install

1. **Copy the plugin.**
   - **RGH / JTAG / RGH3:** rename `AnyLink360_RGH.xex` to `AnyLink360.xex` and copy it to `Hdd1:\AnyLink360.xex` (or `Usb0:\AnyLink360.xex` for USB-only). `AnyLink360_RGH_JTAG.xex` is the same build.
   - **ABadAvatar + XeUnshackle:** rename `AnyLink360_XeUnshackle.xex` to `AnyLink360.xex` and copy it to `Hdd1:\AnyLink360.xex` (or `Usb0:\AnyLink360.xex` for USB-only).
2. **Copy the Manager.** Extract `AnyLink360_Manager_v4.1.zip` to the same drive root (`Hdd1:\` or `Usb0:\`). It creates `Apps\AnyLink 360 Manager\default.xex` with `aurora_assets`, and `Apps\AnyLink 360\xw.presets`.
3. **Add the plugin to `launch.ini`** in a free slot, preferably first:
   ```ini
   plugin1 = Hdd:\AnyLink360.xex
   ```
   For USB-only, use `plugin1 = Usb0:\AnyLink360.xex`.
4. **ABadAvatar + XeUnshackle:** `launch.ini` must be saved on the exploit USB drive: `Usb0:\launch.ini`.
5. **Restart the Xbox** and open **AnyLink 360 Manager** from Aurora.

**Peer Pressure + pploader (experimental):** rename `AnyLink360_PeerPressure.xex` to `AnyLink360.xex`, copy it to `Hdd:\PeerPressure\AnyLink360.xex`, and add `PluginN = Hdd:\PeerPressure\AnyLink360.xex` to `pploader.ini` (do **not** use `launch.ini`). The name in `pploader.ini` must match the file you copied. Peer Pressure and pploader must already be installed.

More detailed manual steps: [README_INSTALL.txt](https://github.com/Tupapa2712/AnyLink360/blob/main/README_INSTALL.txt).

## What's new in v4.1 (summary)

- More reliable Bluetooth at startup and after reboot, with more supported adapters (TP-Link UB500, UB500 Plus, UB600, and others).
- Better support for 8BitDo Pro 3, Flydigi Vader 4 Pro/Direwolf, Razer Wolverine V2 on dashboard 17349, and dashboard 17511.
- **Original Xbox (Xbox Classic) games** now work with AnyLink controllers, including vibration.
- **Peer Pressure + pploader** option in the installer (experimental).
- **Manager buttons** to update from GitHub and download Bluetooth firmware.
- **Installer file source selector:** choose the latest GitHub version or the local files included in the installer.
- USB-only consoles are supported with the manual install.

## Update and Bluetooth

- **Update from the Manager:** open **Settings > ACTUALIZAR (GITHUB)** and press **A**. Needs internet.
- **Bluetooth firmware from the Manager:** open **Settings > FIRMWARE (GITHUB)** and press **A**. Supported Bluetooth adapters only; the Xbox Wireless Adapter is not included. Needs internet.
- **Manual update:** replace the old plugin with the new `.xex` and extract the new `AnyLink360_Manager_v4.1.zip` from the same release.
- **Bluetooth:** plug in a supported USB Bluetooth adapter to use Bluetooth controllers or audio. If it is not found at startup, unplug it and plug it back in after the Xbox starts.
- **PS3 over Bluetooth:** with the Bluetooth adapter connected, plug the PS3 controller into the Xbox by USB once, wait a few seconds, unplug it, and press the PS button.

## Files in this release

- `AnyLink360_Installer.exe` — Windows installer (GitHub or local files).
- `AnyLink360_RGH.xex` / `AnyLink360_RGH_JTAG.xex` — plugin for RGH / JTAG / RGH3.
- `AnyLink360_XeUnshackle.xex` — plugin for ABadAvatar + XeUnshackle.
- `AnyLink360_PeerPressure.xex` — plugin for Peer Pressure + pploader (experimental).
- `AnyLink360_Manager_v4.1.zip` — Manager, artwork, and presets for manual install.
- `AnyLink360_Manager.xex`, `update.txt`, `firmware.txt`, `AnyLink360_firmware.pack` — files used by the Manager update and firmware buttons.

## Important notes and troubleshooting

- **Controller not detected:** check the controller mode, put it in pairing mode, and scan again in **Manager > Bluetooth**.
- **Bluetooth adapter not found at startup:** unplug it and plug it back in after the Xbox starts.
- **Plugin does not load:** make sure AnyLink is in `launch.ini` (or `pploader.ini` for Peer Pressure), in a free slot, and remove other controller/HID/Bluetooth plugins. On ABadAvatar, `launch.ini` must be on `Usb0:`.
- **Original Xbox games:** supported, including vibration.
- **240p Dream (`t240.xex`):** controllers may still not be detected while 240p is active. Disable the 240p add-on for those games if needed.
- **Long-press RB to exit Aurora** and **long-press PS/Guide to power off** may be read as a normal press. Use an original Xbox 360 controller for those two system actions for now.
- **Peer Pressure:** do not edit `launch.ini`. Keep a recovery USB stick with `pploader.ini`. A Peer Pressure update can remove pploader; reinstall it if needed.
- **Feedback:** open an issue at https://github.com/Tupapa2712/AnyLink360/issues with your console model, hack type, controller/adapter model, and `Hdd1:\Apps\AnyLink 360\AnyLink360.log` (or `Usb0:\Apps\AnyLink 360\AnyLink360.log`) and `manager.log` if relevant.

## Support

If AnyLink 360 helped you, you can support future updates on Ko-fi:

☕ **https://ko-fi.com/tupapa2712**

## Credits

- **[t240.xex / 240p Dream](https://github.com/Tupapa2712/xbox360-240p-plugin)** (`Tupapa2712`) — 240p video and CRT-focused emulator frontend compatibility.
- **[AmpJack](https://github.com/Roasted-Codes/AmpJack)** (`Roasted-Codes`) — Xbox controller and headset audio features.
- **[UsbdSecPatch](https://github.com/InvoxiPlayGames/UsbdSecPatch)** (`InvoxiPlayGames`) — controller support on RGH/JTAG consoles.
- **[XInputCapsPatch](https://github.com/dispew/XInputCapsPatch)** (`dispew`) — controller detection support.
- **[hiddriver360](https://github.com/EinTim23/hiddriver360)** (`EinTim23`) — USB controller research.
- **[linux-firmware](https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git)** — Bluetooth firmware files.
- **[Peer Pressure](https://github.com/grimdoomer/Xbox360PeerPressure)** (`grimdoomer`) and **[pploader](https://github.com/proferabg/pploader)** (`proferabg`) — experimental softmod and plugin loader.
- **[XboxTLS](https://github.com/JakobRangel/XboxTLS)** (`Jakob Rangel`) and **[BearSSL](https://www.bearssl.org/)** (`Thomas Pornin`) — secure connection and file checking for the Manager updater.
- **[Blue360](https://github.com/sebastian09781/Blue360)** (`sebastian09781`) and **[bt360](https://github.com/TommyNps/bt360-main_clone_fix-1.0)** (`TommyNps`) — Bluetooth research and testing.

## Disclaimer

AnyLink 360 is tested on real Xbox 360 consoles, but every console and every controller is different. Use it at your own risk. I am not responsible for bricked consoles, NAND damage, or data loss.

This includes the experimental Peer Pressure + pploader version. Peer Pressure changes the console's NAND and hard drive security areas, does not officially support DashLaunch plugins, and loading AnyLink through pploader can prevent the console from starting.
