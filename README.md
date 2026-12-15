# AnyLink 360
<img width="2720" height="1530" alt="AnyLink 360" src="https://github.com/user-attachments/assets/0f303d99-6baa-4a81-a53d-0f3ac74b238a" />

**Play on your Xbox 360 with almost any controller.**

AnyLink 360 is a free add-on for modded Xbox 360 consoles (**RGH / JTAG / RGH3** and **ABadAvatar + XeUnshackle**). It lets you use PS3, PS4, PS5, Xbox One/Series, Switch Pro, GameSir, 8BitDo and many other controllers — wired, with a wireless USB receiver, or over Bluetooth. You can also use Bluetooth and USB headsets, Xbox controller headsets, and USB keyboards and mice. It works in Aurora, the Xbox dashboard, and in games.

> **Bluetooth is optional.** You only need a USB Bluetooth adapter for Bluetooth controllers, headsets or speakers. It is normal for Bluetooth to show as off when no adapter is connected.

> **Only remove plugins that do the same job.** AnyLink 360 can live alongside unrelated plugins. Remove or disable older controller, Bluetooth and USB audio plugins (`UsbdSecPatch`, `HIDDriver`, `BT360.xex`, `xw.xex`, `xa.xex`). The Windows installer does this for you.

## Install (recommended)

1. Download **`AnyLink360_Installer.exe`** from the [latest release](https://github.com/Tupapa2712/AnyLink360/releases/latest).
2. Run it on Windows.
3. Connect to your Xbox by **FTP** (default) or plug the Xbox hard drive into your PC.
4. Choose **RGH / JTAG / RGH3** or **ABadAvatar + XeUnshackle**.
5. Follow the steps. The installer copies everything to the internal hard drive and updates `launch.ini` for you.
6. Reboot the Xbox and open **AnyLink 360 Manager**.

The installer also includes a Bluetooth firmware tool and can install the Xbox Wireless Adapter for Windows.

### Manual install

1. Download the right plugin for your console:
   - RGH / JTAG / RGH3: `AnyLink360_RGH.xex` (or `AnyLink360_RGH_JTAG.xex`; both are the same build).
   - ABadAvatar + XeUnshackle: `AnyLink360_XeUnshackle.xex`.
2. Rename it to **`AnyLink360.xex`** and copy it to **`Hdd1:\AnyLink360.xex`**.
3. Extract **`AnyLink360_Manager_v4.0.zip`** to **`Hdd1:\`** so that `Apps\AnyLink 360 Manager\` appears there.
4. In DashLaunch, add **`Hdd:\AnyLink360.xex`** to a free plugin slot. On ABadAvatar, save `launch.ini` on the exploit USB (`Usb0:`). Remove conflicting plugins and reboot.
5. Open **AnyLink 360 Manager** from Aurora. A green banner means the plugin is active.

> Keep the plugin and Manager on the internal hard drive. On ABadAvatar, `launch.ini` must be saved on the exploit USB.

## What's new in version 4.0

- **PS3 controllers now work over Bluetooth.** Plug a PS3 controller into the Xbox with a USB cable once while your Bluetooth adapter is connected, wait a few seconds, unplug it, then press the PS button. Use the same Bluetooth adapter you will play with. If you use two adapters, do this once for each adapter.
- **Nintendo Switch Pro Controller now works properly over Bluetooth.**
- **Xbox One / Series controllers:** new **Vibration** (0–100%) and **Trigger Vibration** (Impulse Triggers on/off) settings in the Manager.
- **Smoother Bluetooth audio**, including on low-cost Bluetooth adapters.
- **ABadAvatar:** games and apps no longer disappear from Aurora after closing the Manager.
- **Better Bluetooth reliability** with several devices, at startup, and when a controller is used together with audio.
- Many small fixes for freezes, disconnects, headsets and the installer.

See the [v4.0 release notes](https://github.com/Tupapa2712/AnyLink360/releases/tag/v4.0.0) for the full list.

## Supported devices (summary)

- **Controllers:** PS3, PS4, PS5, Xbox One/Series, Original Xbox, Switch Pro, GameSir, 8BitDo, Flydigi, GuliKit, iPega, Hitbox and fightsticks, PS3 guitars and drums, and most USB or Bluetooth controllers.
- **Audio:** Bluetooth headsets and speakers, USB headsets and DACs, 2.4 GHz wireless headsets, and 3.5 mm headsets connected to an Xbox One/Series controller (game/chat balance, equalizer, surround sound, mic test and on-screen mixer).
- **Keyboard and mouse:** USB keyboard and mouse in Aurora and in games.
- **Xbox Wireless Adapter for Windows** is supported.
- **GameSir G7 Pro tip:** set it to **1000 Hz** in the GameSir app and save the profile.

Some controllers may need button remapping in **Manager → Controls → Remap**. How many Bluetooth devices work at the same time depends on your adapter.

## Troubleshooting

- **A device does not appear or does not connect:** make sure it is in pairing mode and the Bluetooth adapter is connected. Then open **Manager → Bluetooth** and search again.
- **PS3 controller over Bluetooth:** plug it in by USB once with the Bluetooth adapter connected, then unplug it and press the PS button.
- **Bluetooth adapter not found at startup:** unplug it and plug it back in after the Xbox has started. Some low-cost adapters need this.
- **Need help:** open an issue on [GitHub](https://github.com/Tupapa2712/AnyLink360/issues). Add `Hdd1:\Apps\AnyLink 360\AnyLink360.log` and, if the problem is in the Manager, `manager.log`.

## Support

If AnyLink 360 helped you, you can support future updates on Ko-fi:

☕ **https://ko-fi.com/tupapa2712**

## Credits

- **[AmpJack](https://github.com/Roasted-Codes/AmpJack)** (`Roasted-Codes`) — Xbox controller and headset audio features.
- **[UsbdSecPatch](https://github.com/InvoxiPlayGames/UsbdSecPatch)** (`InvoxiPlayGames`) — controller support on RGH/JTAG consoles.
- **[XInputCapsPatch](https://github.com/dispew/XInputCapsPatch)** (`dispew`) — controller capability reporting.
- **[hiddriver360](https://github.com/EinTim23/hiddriver360)** (`EinTim23`) — USB HID reference.
- **[linux-firmware](https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git)** — Bluetooth firmware files.

## Thanks

- **[sebastian09781 — Blue360](https://github.com/sebastian09781/Blue360)**
- **[TommyNps — bt360-main_clone_fix](https://github.com/TommyNps/bt360-main_clone_fix-1.0)**
- Everyone on Reddit and GitHub who tested builds and shared logs.

## Disclaimer

Tested on real Xbox 360 consoles, but every setup is different. Use this software **at your own risk**. I am not responsible for bricked, damaged or corrupted consoles.
