# AnyLink 360 v3.0

Use almost any controller and headphones on your Xbox 360 — wired or Bluetooth.

## What you need

- A **modded Xbox 360** (RGH / JTAG, or ABadAvatar + XeUnshackle).
- The **internal hard drive** (`Hdd1:`) of the console — the plugin and the Manager must go there, never on a USB drive.
- A **USB Bluetooth adapter (dongle)** if you want to use Bluetooth controllers or Bluetooth headphones. The Xbox 360 has no built-in Bluetooth. Wired (USB) controllers and USB audio work without an adapter.

## What's new in v3.0

- **More Bluetooth adapters work (BT 4.0 to 5.x).** The installer now includes the firmware for many adapters (Realtek and Broadcom), so adapters like the TP-Link UB500 / UB600 work out of the box.
- **2.4 GHz wireless dongles** (GameSir, 8BitDo, iPega/shanwan) are detected again.
- **GuliKit Hyperlink 2** controller supported.
- **Audio through the controller's headphone jack (experimental)** on DualShock 4 (PS4) and DualSense (PS5).
- **7 languages**: English, Spanish, Portuguese, French, Russian, Polish and German.
- **Vibration fixed** on DualShock 4.
- **Aurora cover art fixed.**
- **A Windows installer** that does everything for you (plugin, Manager, cover art, Bluetooth firmware) and detects your console type.

## How to install (the easy way)

1. Download `AnyLink360_Installer.exe` (and keep the plugin files, `Apps` and `Aurora` folders next to it).
2. Connect your Xbox 360 internal hard drive to a PC (USB/SATA adapter) or use FTP.
3. Run the installer. Choose your console type (RGH or ABadAvatar) and follow the steps.
4. Reboot the console and open the Manager from Aurora.

Or install manually: see the [README](https://github.com/Tupapa2712/AnyLink360) for the step-by-step guide.

## Credits

- [UsbdSecPatch](https://github.com/InvoxiPlayGames/UsbdSecPatch)
- [XInputCapsPatch](https://github.com/dispew/XInputCapsPatch)
- [hiddriver360](https://github.com/EinTim23/hiddriver360)
- [AmpJack](https://github.com/Roasted-Codes/AmpJack) — collaborator and contributor (controller headset-audio research).

Special thanks to sebastian09781 (Blue360), TommyNps (bt360-main_clone_fix) and the Xbox 360 homebrew community.
