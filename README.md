# AnyLink 360
<img width="2720" height="1530" alt="AnyLink 360" src="https://github.com/user-attachments/assets/0f303d99-6baa-4a81-a53d-0f3ac74b238a" />

**Use almost any controller, headset, keyboard, or mouse on your Xbox 360.**

AnyLink 360 works with **RGH / JTAG / RGH3**, **ABadAvatar + XeUnshackle**, and **Peer Pressure + pploader (experimental)**.

You can use wired controllers, wireless USB controllers, and Bluetooth controllers. Bluetooth headsets, USB headsets, keyboards, and mice also work. AnyLink 360 works in Aurora, in the Xbox dashboard, and in games.

> **Bluetooth is optional.** You only need a USB Bluetooth adapter if you want to use Bluetooth controllers, headsets, or speakers. It is normal for Bluetooth to show as off when no adapter is connected.

## Peer Pressure + pploader (EXPERIMENTAL)

**Only use this version if you already have Peer Pressure and pploader installed.**

Peer Pressure changes protected system areas of the console (often called the NAND) and hard drive security areas. If something goes wrong, you may need special hardware to recover the console. Peer Pressure does not officially support plugins loaded by DashLaunch. Loading AnyLink through pploader is experimental and can make the console unstable or stop it from starting.

**Use at your own risk. I am not responsible for a console that will not start, for NAND damage, or for data loss.** Back up your console, keep a USB stick with a working `pploader.ini` file, and do not install this on a console you cannot recover.

The AnyLink installer does **not** install Peer Pressure or pploader. Install those first.

Peer Pressure and pploader are separate projects: [Peer Pressure](https://github.com/grimdoomer/Xbox360PeerPressure) and [pploader](https://github.com/proferabg/pploader).

## Install (easiest way)

1. Download **`AnyLink360_Installer.exe`** from the [latest release](https://github.com/Tupapa2712/AnyLink360/releases/latest).
2. Run it on Windows.
3. Connect to your Xbox over your network (FTP) or plug the Xbox hard drive into your PC.
4. Choose your console type:
   - **RGH / JTAG / RGH3**
   - **ABadAvatar + XeUnshackle**
   - **Peer Pressure + pploader (experimental)**
5. Follow the steps on screen. The installer tries to download the newest files from GitHub. If it cannot connect, it uses the files already included in the installer.
6. Restart the Xbox and open **AnyLink 360 Manager** from Aurora.

Before installing, remove or disable other controller, Bluetooth, and USB audio plugins.

**Important for Peer Pressure:** do not edit `launch.ini`. The installer updates the plugin list that pploader uses.

**No internal hard drive?** The Windows installer is made for consoles with an internal hard drive. For a USB-only console, follow the [manual install instructions](README_INSTALL.txt).

## Manual install

Use this if you have no internal hard drive, or if you prefer to copy the files yourself.

- **RGH / JTAG / RGH3:** copy `AnyLink360_RGH.xex` to `Hdd1:\AnyLink360.xex` (or `Usb0:\AnyLink360.xex`), add it to `launch.ini`, and extract `AnyLink360_Manager_v4.1.zip` to the same drive.
- **ABadAvatar + XeUnshackle:** use `AnyLink360_XeUnshackle.xex` instead. On ABadAvatar, `launch.ini` must be on the exploit USB drive (`Usb0:\`).
- **Peer Pressure:** copy `AnyLink360_PeerPressure.xex` to `Hdd:\PeerPressure\AnyLink360.xex`, add it to `pploader.ini`, and do not use `launch.ini`.
- **USB-only console:** put the plugin, Manager, and `launch.ini` on `Usb0:`.

The complete step-by-step manual instructions are in [README_INSTALL.txt](README_INSTALL.txt).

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

## Update from the Manager

Open **Settings > ACTUALIZAR (GITHUB)** and press **A**. The Manager downloads the correct plugin and the newest Manager, checks the files, keeps a backup, and restarts the Manager. Restart the Xbox after updating.

Open **Settings > FIRMWARE (GITHUB)** and press **A** to download firmware for supported Bluetooth adapters. Restart the Xbox after updating. The Xbox Wireless Adapter for Windows is not included here; use the PC installer's **Bluetooth Dongle Firmware Tool** for that adapter.

Both buttons need an internet connection. If a download fails, the old files stay in place.

To update manually, replace the old plugin and extract **`AnyLink360_Manager_v4.1.zip`** from the same release.

## Supported devices

- **Controllers:** PS3, PS4, PS5, Xbox One and Xbox Series, original Xbox, Switch Pro, GameSir, 8BitDo, Flydigi Vader 4 Pro and Direwolf, GuliKit, iPega, Hitbox and fightsticks, PS3 guitars and drums, and most USB or Bluetooth controllers.
- **Bluetooth adapters:** CSR 4.0 and compatible adapters, TP-Link UB500 / UB500 Plus / UB600, ASUS USB-BT500, and many other common Bluetooth adapters. Some newer combo Bluetooth/Wi-Fi adapters are experimental.
- **Audio:** Bluetooth headsets and speakers, USB headsets and USB audio adapters, wireless headsets, and 3.5 mm headsets connected to an Xbox One/Series controller.
- **Keyboard and mouse:** USB keyboard and mouse in Aurora and in games.
- **Xbox Wireless Adapter for Windows:** supported. Its firmware is installed only with the PC installer's Bluetooth Dongle Firmware Tool.
- **GameSir G7 Pro tip:** set the controller to 1000 Hz in the GameSir app and save the profile.
- Some controllers may need button changes in **Manager > Controls > Remap**.

How many Bluetooth devices work at the same time depends on your Bluetooth adapter.

## Known limitations

- **Original Xbox games:** in games running through the Xbox original-games emulator, only original Xbox 360 controllers connected to the console's USB ports were reported to work. The virtual AnyLink controller may not be recognized. Use an original Xbox 360 controller for those games for now.
- **240p Dream (t240.xex):** the compatibility work in v4.1 did not resolve this in testing. Controllers may still not be detected while 240p is active. Use an original Xbox 360 controller or run the console without the 240p add-on when using AnyLink, for now.
- **Long-press RB to exit Aurora** and **long-press PS/Guide to turn off the console** may be read as a normal press. Use an original Xbox 360 controller for those two system actions for now.
- Some low-cost Bluetooth adapters need to be unplugged and plugged back in after the console starts.
- The firmware tool only helps supported Bluetooth adapters. It cannot make an unsupported controller work. The controller must also be in the correct mode.
- **Peer Pressure + pploader is experimental.** Peer Pressure does not officially support DashLaunch plugins. This version can cause instability, controller input loss, or failure to start. A Peer Pressure update may remove pploader; reinstall it if needed.
- **No internal hard drive:** use the manual install. The Windows installer currently targets the internal hard drive.
- **Update and firmware buttons:** both need an internet connection. A missing release file or a bad download stops the update and keeps the old files.
- **Xbox Wireless Adapter firmware** is not available in the Manager's firmware button.

## Troubleshooting

- **A controller or headset does not appear:** make sure it is in pairing mode and the Bluetooth adapter is connected. Then open **Manager > Bluetooth** and search again.
- **PS3 controller over Bluetooth:** plug it into the Xbox with a USB cable once while the Bluetooth adapter is connected. Wait a few seconds, unplug it, and press the PS button.
- **Bluetooth adapter not found at startup:** unplug it and plug it back in after the Xbox starts.
- **No internal hard drive:** follow the manual install steps in [README_INSTALL.txt](README_INSTALL.txt).
- **No controller in an original Xbox game:** this is a known limitation. Use an original Xbox 360 controller for now.
- **Peer Pressure plugin does not load:** make sure Peer Pressure and pploader are installed. Reinstall AnyLink with the Peer Pressure option and restart the Xbox. Do not use `launch.ini` for Peer Pressure. If the installer cannot see your USB drive, use FTP mode instead.
- **Update or firmware download fails:** check the internet connection and try again. If it keeps failing, open an issue and include `manager.log`.
- **Manager does not show the plugin:** restart the Xbox, then open the Manager again.

If you need help, open an issue: https://github.com/Tupapa2712/AnyLink360/issues

Include your console model, how it is modified, the exact controller or adapter model, and these files when possible:

- `Hdd1:\Apps\AnyLink 360\AnyLink360.log` (or `Usb0:\Apps\AnyLink 360\AnyLink360.log`)
- `manager.log` if the problem is in the Manager

## More details

For the full list of confirmed devices and known issues, see [COMPATIBILITY.md](COMPATIBILITY.md).

For more details about this version, see [RELEASE_NOTES_v4.1.md](RELEASE_NOTES_v4.1.md).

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
