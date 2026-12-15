# AnyLink 360 v4.1
<img width="2720" height="1530" alt="AnyLink 360" src="https://github.com/user-attachments/assets/0f303d99-6baa-4a81-a53d-0f3ac74b238a" />

**Use almost any controller, headset, keyboard, or mouse on your Xbox 360.**

AnyLink 360 works with **RGH / JTAG / RGH3**, **ABadAvatar + XeUnshackle**, and **Peer Pressure + pploader (experimental)**.

> **Bluetooth is optional.** You only need a USB Bluetooth adapter if you want to use Bluetooth controllers, headsets, or speakers. It is normal for Bluetooth to show as off when no adapter is connected.

> **Peer Pressure + pploader is experimental. Use it at your own risk.** Peer Pressure changes protected system areas of the console and hard drive security areas. A failed installation may need special hardware to recover the console. Peer Pressure does not officially support plugins loaded by DashLaunch, and loading AnyLink through pploader can make the console unstable or stop it from starting. **I am not responsible for a console that will not start, for NAND damage, or for data loss.**

## What's new in version 4.1

- **Bluetooth works more reliably at startup.** Common Bluetooth adapters are detected more consistently, and paired controllers reconnect after a restart.
- **More Bluetooth adapters are supported,** including TP-Link UB500, UB500 Plus, and UB600.
- **8BitDo Pro 3 and Bluetooth reconnects:** paired controllers keep their connection after a reboot.
- **Flydigi Vader 4 Pro and Direwolf:** added support for their normal modes. If your Flydigi controller only shows up as an Xbox controller, switch it to its standard controller mode (DInput).
- **Razer Wolverine V2 on older dashboard version 17349:** the controller is now detected.
- **Xbox dashboard version 17511 is now supported.**
- **USB-only consoles are supported** with the manual install.
- **Peer Pressure + pploader (experimental):** the installer now has a Peer Pressure option, and the Manager can update this version.
- **Manager update button:** open **Settings > ACTUALIZAR (GITHUB)** and press **A** to update the plugin and Manager from GitHub.
- **Manager firmware button:** open **Settings > FIRMWARE (GITHUB)** and press **A** to download firmware for supported Bluetooth adapters.
- **The Windows installer can download the newest version from GitHub.** If there is no internet connection, it uses the files included in the installer.
- **Fixed the incorrect "plugin on disk" message** that could appear when the plugin and Manager were from different versions.

## How to install

1. Download **`AnyLink360_Installer.exe`** from this release.
2. Run it on Windows.
3. Connect to your Xbox over your network (FTP) or plug the Xbox hard drive into your PC.
4. Choose **RGH / JTAG / RGH3**, **ABadAvatar + XeUnshackle**, or **Peer Pressure + pploader (experimental)**.
5. Follow the steps on screen. The installer tries to download the newest files from GitHub. If it cannot connect, it uses the files already included in the installer.
6. Restart the Xbox and open **AnyLink 360 Manager** from Aurora.

Before installing, remove or disable other controller, Bluetooth, and USB audio plugins.

**Important for Peer Pressure:** do not edit `launch.ini`. The installer updates the plugin list that pploader uses.

**No internal hard drive?** The Windows installer is made for consoles with an internal hard drive. For a USB-only console, follow the [manual install steps](https://github.com/Tupapa2712/AnyLink360/blob/main/README_INSTALL.txt).

## Peer Pressure + pploader (EXPERIMENTAL)

**Only use this version if you already have Peer Pressure and pploader installed.** The AnyLink installer does **not** install Peer Pressure or pploader.

Peer Pressure and pploader are separate projects: [Peer Pressure](https://github.com/grimdoomer/Xbox360PeerPressure) and [pploader](https://github.com/proferabg/pploader).

- Install Peer Pressure and pploader first.
- Keep a USB stick with a working `pploader.ini` file, and back up your console.
- The installer copies AnyLink to the Peer Pressure folder and adds it to the plugin list.
- It adds AnyLink in a free place and does not replace other plugins. If there is no free place, it stops and tells you.
- **Do not use `launch.ini` for Peer Pressure.**
- Restart the Xbox after installing or changing the plugin list.
- A Peer Pressure update can remove pploader. Reinstall pploader and AnyLink if needed.
- If the installer cannot see your USB drive, use FTP mode instead.

## Update from the Manager

Open **Settings > ACTUALIZAR (GITHUB)** and press **A**. The Manager downloads the correct plugin and the newest Manager, checks the files, keeps a backup, and restarts the Manager. Restart the Xbox after updating.

Open **Settings > FIRMWARE (GITHUB)** and press **A** to download firmware for supported Bluetooth adapters. Restart the Xbox after updating. The Xbox Wireless Adapter for Windows is not included here; use the PC installer's **Bluetooth Dongle Firmware Tool** for that adapter.

Both buttons need an internet connection. If a download fails, the old files stay in place.

To update manually, replace the old plugin and extract **`AnyLink360_Manager_v4.1.zip`** from this release.

## Files in this release

- `AnyLink360_Installer.exe` — the easy installer for Windows.
- `AnyLink360_RGH.xex` — plugin for RGH / JTAG / RGH3.
- `AnyLink360_RGH_JTAG.xex` — the same build as the RGH plugin.
- `AnyLink360_XeUnshackle.xex` — plugin for ABadAvatar + XeUnshackle.
- `AnyLink360_PeerPressure.xex` — plugin for Peer Pressure + pploader (experimental).
- `AnyLink360_Manager_v4.1.zip` — the Manager, cover art, and presets for manual installation.
- `AnyLink360_Manager.xex` — Manager file used by the update button inside the Manager.
- `update.txt` — small file used by the Manager's update button.
- `firmware.txt` — small file used by the Manager's firmware button.
- `AnyLink360_firmware.pack` — Bluetooth firmware files used by the Manager's firmware button.

You do not need to download the small update files by hand. The Manager uses them automatically.

## Important notes

- **Original Xbox games:** only original Xbox 360 controllers connected to the console's USB ports were reported to work in original Xbox games. The virtual AnyLink controller may not be recognized. Use an original Xbox 360 controller for those games for now.
- **240p Dream (t240.xex):** the compatibility work in v4.1 did not resolve this in testing. Controllers may still not be detected while 240p is active. Use an original Xbox 360 controller or run the console without the 240p add-on when using AnyLink, for now.
- **Long-press RB to exit Aurora** and **long-press PS/Guide to turn off the console** may be read as a normal press. Use an original Xbox 360 controller for those two system actions for now.
- Some low-cost Bluetooth adapters need to be unplugged and plugged back in after the Xbox starts.
- The firmware button only helps supported Bluetooth adapters. It cannot make an unsupported controller work. The controller must also be in the correct mode.
- If a Bluetooth adapter or controller does not appear at startup, unplug it and plug it back in after the Xbox starts.
- Keep the plugin and Manager on the same drive.
- On ABadAvatar + XeUnshackle, `launch.ini` must be saved on the exploit USB drive (`Usb0:`).
- The Xbox Wireless Adapter firmware is available only through the PC installer's Bluetooth Dongle Firmware Tool.

## Feedback

Before opening an issue, please check the troubleshooting section in the [README](https://github.com/Tupapa2712/AnyLink360/blob/main/README.md).

If something still does not work, open an issue here: https://github.com/Tupapa2712/AnyLink360/issues

Please include your console model, how it is modified, the exact controller or adapter model, and these files when possible:

- `Hdd1:\Apps\AnyLink 360\AnyLink360.log` (or `Usb0:\Apps\AnyLink 360\AnyLink360.log`)
- `manager.log` if the problem is in the Manager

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

## Thanks

- **[sebastian09781 — Blue360](https://github.com/sebastian09781/Blue360)**
- **[TommyNps — bt360-main_clone_fix](https://github.com/TommyNps/bt360-main_clone_fix-1.0)**
- Everyone on Reddit and GitHub who tested builds and shared logs, including the 360 Slim USB-only test with CSR 4.0 and PS4.

## Disclaimer

AnyLink 360 is tested on real Xbox 360 consoles, but every console and every controller is different. Use it at your own risk. I am not responsible for bricked consoles, NAND damage, or data loss.

This includes the experimental Peer Pressure + pploader version. Peer Pressure changes the console's NAND and hard drive security areas, does not officially support DashLaunch plugins, and loading AnyLink through pploader can prevent the console from starting.
