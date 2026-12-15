# AnyLink 360 v4.1
<img width="2720" height="1530" alt="AnyLink 360" src="https://github.com/user-attachments/assets/0f303d99-6baa-4a81-a53d-0f3ac74b238a" />

**Play on your Xbox 360 with almost any controller.**

AnyLink 360 is a free add-on for modded Xbox 360 consoles (**RGH / JTAG / RGH3**, **ABadAvatar + XeUnshackle**, and **Peer Pressure + pploader**). It lets you use PS3, PS4, PS5, Xbox One/Series, original Xbox, Switch Pro, GameSir, 8BitDo, Flydigi and many other controllers — wired, with a wireless USB receiver, or over Bluetooth. You can also use Bluetooth and USB headsets, Xbox controller headsets, and USB keyboards and mice. It works in Aurora, the Xbox dashboard, and in games.

> **Bluetooth is optional.** You only need a USB Bluetooth adapter for Bluetooth controllers, headsets or speakers. It is normal for Bluetooth to show as off when no adapter is connected.

> **Only remove plugins that do the same job.** AnyLink 360 can live alongside unrelated plugins. For best results, remove or disable older controller, Bluetooth and USB audio plugins (`UsbdSecPatch`, `HIDDriver`, `BT360.xex`, `xw.xex`, `xa.xex`) and put AnyLink **first** in `launch.ini`. The Windows installer does this for you.

> **Update the plugin and Manager together.** v4.1 uses IPC v4.1. The v4.1 Manager will not detect the old v4.0 plugin, and the v4.0 Manager will not detect the v4.1 plugin. The installer updates both; manual users must replace both files.

## Install (recommended)

1. Download **`AnyLink360_Installer.exe`** from the [latest release](https://github.com/Tupapa2712/AnyLink360/releases/latest).
2. Run it on Windows.
3. Connect to your Xbox by **FTP** (default) or plug the Xbox hard drive into your PC.
4. Choose **RGH / JTAG / RGH3** or **ABadAvatar + XeUnshackle**.
5. Follow the steps. The installer copies everything to the internal hard drive and updates `launch.ini` for you.
6. Reboot the Xbox and open **AnyLink 360 Manager**.

The installer also includes a Bluetooth firmware tool and can install the Xbox Wireless Adapter for Windows.

### Manual install (internal HDD or USB only)

1. Download the right plugin for your console:
   - RGH / JTAG / RGH3: `AnyLink360_RGH.xex` (or `AnyLink360_RGH_JTAG.xex`; both are the same build).
   - ABadAvatar + XeUnshackle: `AnyLink360_XeUnshackle.xex`.
2. Rename it to **`AnyLink360.xex`** and copy it to:
   - with an internal HDD: **`Hdd1:\AnyLink360.xex`**.
   - without an internal HDD: **`Usb0:\AnyLink360.xex`**.
3. Extract **`AnyLink360_Manager_v4.1.zip`** to the same root (`Hdd1:\` or `Usb0:\`) so that `Apps\AnyLink 360 Manager\` appears there.
4. In DashLaunch, add AnyLink to a free plugin slot and put it first, for example `plugin1 = Hdd:\AnyLink360.xex` or `plugin1 = Usb0:\AnyLink360.xex`. Remove conflicting plugins and reboot.
   - On ABadAvatar, save `launch.ini` on the exploit USB (`Usb0:`).
   - On **Peer Pressure**, load AnyLink through **pploader**.
5. Open **AnyLink 360 Manager** from Aurora. A green banner means the plugin is active.

> **No internal HDD:** a community test on an Xbox 360 Slim with no hard disk worked with everything installed manually on `Usb0:` (plugin, Manager and `launch.ini` on USB), using a CSR 4.0 dongle and an aftermarket PS4 controller. The Windows installer still targets the internal HDD; use the manual steps for a USB-only setup.

> **No HDD / Peer Pressure:** keep all AnyLink files on the same USB root and make sure that USB is connected before the console starts. Remove other plugins and try AnyLink first.

## What's new in version 4.1

- **Bluetooth adapters:** fixed cold-boot recovery for CSR 4.0 clones. **TP-Link UB500 / UB500 Plus / UB600** now use BLE Extended Scan, avoiding the legacy-scan timeout of the RTL8761BU. BLE is enabled by default.
- **8BitDo Pro 3 / Bluetooth reconnect:** `config.ini` and Link Keys are now read through the NT filesystem even before the drive letter is mounted. Paired devices reconnect after a reboot instead of forgetting their keys (GitHub #42).
- **Flydigi Vader 4 Pro and Direwolf:** support for the DInput / 2.4 GHz vendor interface (including Home/Guide), BLE decoding, and a full Switch Pro handshake. For Flydigi units that only expose native XInput and no vendor HID interface, use **DInput mode**.
- **OG Xbox (original Xbox games):** a title-specific XeFu input path, so the virtual controller works in Xbox Classic games, not just in the dashboard and 360 games.
- **t240.xex / 240p Dream 3.1:** compatibility mode keeps AnyLink at its safe base address, skips the HUD hook when `t240.xex` is loaded, and leaves mouse/keyboard capture to `hidmouse.xex` when that plugin is loaded.
- **Razer Wolverine V2 on kernel 17349:** the GIP bridge now has a direct mode on kernels without the 17559 Usbd DPC address. Reconnect the controller after boot for the first test.
- **Kernel 17511** support moved into the standard build.
- **More Bluetooth reliability:** scan responses are merged so controller names are not lost between packets, and Flydigi/Vader names are accepted for automatic BLE connection.
- Many small fixes for controllers, receivers, Bluetooth cold boot, storage paths and the Manager/installer.

See the [v4.1 release notes](RELEASE_NOTES_v4.1.md) for the full list, and [COMPATIBILITY.md](COMPATIBILITY.md) for the confirmed hardware and known limitations.

## Supported devices (summary)

- **Controllers:** PS3, PS4, PS5, Xbox One/Series, Original Xbox, Switch Pro, GameSir, 8BitDo, Flydigi Vader 4 Pro / Direwolf, GuliKit, iPega, Hitbox and fightsticks, PS3 guitars and drums, and most USB or Bluetooth controllers.
- **Bluetooth adapters:** CSR 4.0 / clones, TP-Link UB500 / UB500 Plus / UB600, ASUS USB-BT500, and many Realtek/Broadcom adapters. The AIC8800D80 combo adapter is experimental.
- **Audio:** Bluetooth headsets and speakers, USB headsets and DACs, 2.4 GHz wireless headsets, and 3.5 mm headsets connected to an Xbox One/Series controller (game/chat balance, equalizer, surround sound, mic test and on-screen mixer).
- **Keyboard and mouse:** USB keyboard and mouse in Aurora and in games.
- **Xbox Wireless Adapter for Windows** is supported.
- **GameSir G7 Pro tip:** set it to **1000 Hz** in the GameSir app and save the profile.

Some controllers may need button remapping in **Manager → Controls → Remap**. How many Bluetooth devices work at the same time depends on your adapter.

## Bluetooth firmware tool: what it can and cannot do

The installer includes firmware upload for supported chipsets (for example Realtek RTL8761BU and several Broadcom adapters). It is **not a 100% compatibility guarantee**:

- It only helps when the adapter's chipset and firmware revision are in the database.
- It cannot add a new controller protocol. Flydigi, Direwolf, Switch, PS4 and Xbox controllers need protocol support in the plugin.
- It does not cover combo Bluetooth + Wi-Fi adapters such as the AIC8800D80, and it does not change 2.4 GHz controller dongles.
- CSR 4.0 clones use ROM firmware; they need correct cold-boot timing and recovery, which v4.1 improves.
- The controller must be in the right mode and pairing mode.

Full details and the list of known limitations are in [COMPATIBILITY.md](COMPATIBILITY.md).

## Known limitations

- **Long-press RB to exit Aurora** to the stock dashboard and **long-press PS/Guide to power off** can register as a simple press when using a controller through AnyLink. Use the original Xbox 360 controller for those two system actions for now.
- Some low-cost Bluetooth adapters may still need to be unplugged and plugged in again after the console starts.
- If a controller is not detected while 240p is active, send `AnyLink360.log`, the t240 version and whether `hidmouse.xex` is loaded.

## Troubleshooting

- **A device does not appear or does not connect:** make sure it is in pairing mode and the Bluetooth adapter is connected. Then open **Manager → Bluetooth** and search again.
- **PS3 controller over Bluetooth:** plug it in by USB once with the Bluetooth adapter connected, then unplug it and press the PS button.
- **Bluetooth adapter not found at startup:** unplug it and plug it back in after the Xbox has started. Some low-cost adapters need this.
- **No internal HDD / USB-only install:** put AnyLink first in `launch.ini`, remove other plugins, and keep the USB with the plugin, Manager and `launch.ini` connected.
- **No controller in an OG Xbox game:** make sure the game is actually running through XeFu (`0xFFFE07D2`) and send the log.
- **Need help:** open an issue on [GitHub](https://github.com/Tupapa2712/AnyLink360/issues). Add `Hdd1:\Apps\AnyLink 360\AnyLink360.log` (or `Usb0:\...`), and `manager.log` if the problem is in the Manager.

## Support

If AnyLink 360 helped you, you can support future updates on Ko-fi:

☕ **https://ko-fi.com/tupapa2712**

## Credits

- **[t240.xex / 240p Dream](https://github.com/Tupapa2712/xbox360-240p-plugin)** (`Tupapa2712`) — 240p video and CRT-focused emulator frontend compatibility.
- **[AmpJack](https://github.com/Roasted-Codes/AmpJack)** (`Roasted-Codes`) — Xbox controller and headset audio features.
- **[UsbdSecPatch](https://github.com/InvoxiPlayGames/UsbdSecPatch)** (`InvoxiPlayGames`) — controller support on RGH/JTAG consoles.
- **[XInputCapsPatch](https://github.com/dispew/XInputCapsPatch)** (`dispew`) — controller capability reporting.
- **[hiddriver360](https://github.com/EinTim23/hiddriver360)** (`EinTim23`) — USB HID reference.
- **[linux-firmware](https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git)** — Bluetooth firmware files.
- **[Peer Pressure](https://github.com/grimdoomer/Xbox360PeerPressure)** + **pploader** — community softmod/plugin-loader path.

## Thanks

- **[sebastian09781 — Blue360](https://github.com/sebastian09781/Blue360)**
- **[TommyNps — bt360-main_clone_fix](https://github.com/TommyNps/bt360-main_clone_fix-1.0)**
- Everyone on Reddit and GitHub who tested builds and shared logs, including the 360 Slim USB-only test with CSR 4.0 and PS4.

## Disclaimer

Tested on real Xbox 360 consoles, but every setup is different. Use this software **at your own risk**. I am not responsible for bricked, damaged or corrupted consoles.
