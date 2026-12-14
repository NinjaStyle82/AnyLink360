# AnyLink 360 v3.0

**Use almost any controller, headset, or keyboard & mouse on your Xbox 360 — wired or wireless.**
Supports **RGH / JTAG / RGH3** and **ABadAvatar + XeUnshackle**.

> **Bluetooth is OPTIONAL:** No Bluetooth adapter is needed for wired controllers, 2.4 GHz controller dongles, Xbox controller 3.5 mm headsets, USB headsets, or keyboards & mice. *(Bluetooth showing OFF when no USB Bluetooth adapter is plugged in is completely normal.)*

> **Remove Only Conflicting Plugins:** You can install AnyLink 360 in any free plugin slot and keep your unrelated plugins. Only disable or remove older controller, Bluetooth, or USB audio plugins (`UsbdSecPatch`, `HIDDriver`, `BT360.xex`, `xw.xex`, `xa.xex`) so they don't clash. *(The installer cleans them up automatically.)*

---

## Easiest Install — `AnyLink360_Installer.exe`

Everything (both plugins, Manager with cover art, sound presets, and 36 Bluetooth firmwares) is inside **`AnyLink360_Installer.exe`**:

1. Open **`AnyLink360_Installer.exe`** on Windows.
2. Connect over **FTP** *(default)* or plug your Xbox drive into your PC *(Windows `C:` drive is blocked for safety)*.
3. Choose **RGH / JTAG** or **ABadAvatar + XeUnshackle** and follow the wizard.
4. It automatically deletes old files/configs, removes conflicting plugins, keeps your Aurora boot path safe, installs the plugin + Manager to **`Hdd1:`**, and sets up **`launch.ini`** *(automatically saving both **`Usb0:`** and **`Hdd1:`** over FTP on ABadAvatar)*.
5. Reboot your Xbox 360 and open **AnyLink 360 Manager**.

*(Includes a built-in **Bluetooth Dongle Firmware Tool**, a **Firmware-only upload** option that never touches Aurora/`launch.ini`, and a one-click checkbox for the **Xbox Wireless Adapter for Windows**.)*

> **Important for ABadAvatar + XeUnshackle:** Keep **`AnyLink360.xex`** and the Manager on **`Hdd1:`** (running the plugin from USB can cause crashes), and always save **`launch.ini`** on **`Usb0:`** pointing to `Hdd:\AnyLink360.xex`.

---

## What's New & Fixed in v3.0

- **AmpJack Integration:** Wired Xbox One/Series controllers, 3.5 mm controller headset + mic audio, in-game MixAmp HUD (Game/Chat balance, 5-band EQ, 5.1 virtual surround, sidetone, noise gate, mic test), LAN Team Voice, and **Xbox Wireless Adapter for Windows** support.
- **More Controllers & 2.4 GHz Dongles:** **GameSir** (**G7 Pro** [tip: set to **1000 Hz** in PC app and save profile], **Super Nova**, **Cyclone 1/2**, Nova Lite, G4 Pro), **GuliKit Hyperlink 2 / Gen 2**, **8BitDo**, **Flydigi**, **iPega**, **Hitbox / fightsticks**, **PS3 Guitar Hero / Rock Band**, **Original Xbox pads**, plus **PS3 / PS4 / PS5** (wired & Bluetooth rumble fixed), Xbox One/Series, and generic pads.
- **New Hitbox Option:** Added **Left Stick → D-Pad** in **Manager → Controls → Remap** for fighting games that only use D-Pad.
- **Better Bluetooth & Audio:** Plug-and-play support for **TP-Link UB500 / UB600**, **ASUS USB-BT500**, **UGREEN CM748 BT 5.4**, and 36+ Realtek/Broadcom/CSR dongles, plus support for **2.4 GHz wireless USB headsets** in PC mode (like **RIG 800 HX**) and USB DACs.
- **USB Keyboard & Mouse Everywhere:** Works inside **Aurora and all games**, not just menus.
- **7 Languages & Crisp Cover Art:** Starts in **English** by default (switchable in Manager; fixed Polish accents) with clean cover art for Aurora and other dashboards.
- **Stability & Bug Fixes:**
  - Fixed **2–3 minute console freezes** when playing with Bluetooth controllers.
  - Fixed **cold/warm-boot Bluetooth errors** on Realtek dongles (automatic recovery without popping an error).
  - Fixed **RGH / RGH3 boot-logo freezes**.
  - Fixed startup issue where the Manager showed active while saving failed with *"plugin not detected"* and **`AnyLink360.log`** was missing.
  - Fixed PS4/PS5 wired rumble, installer slot detection, missing Manager in installer, red lights, storage/Wi-Fi lockouts, and ABadAvatar USB audio freezes.

---

## Log File & Feedback

- Want a controller/feature added or still hitting an issue? Open an issue here: https://github.com/Tupapa2712/AnyLink360/issues
- Attach **`Hdd1:\Apps\AnyLink 360\AnyLink360.log`** *(and **`manager.log`** if needed)* so I can check it quickly.

---

## Support the Project

If AnyLink 360 helped you out and you want to support future updates and bringing similar projects to **PS3, Wii U, and Original Xbox**, donations on Ko-fi start at **$1**:

☕ **https://ko-fi.com/tupapa2712**

---

## Credits & Thanks

- **Credits:** [AmpJack](https://github.com/Roasted-Codes/AmpJack) (`Roasted-Codes`), [UsbdSecPatch](https://github.com/InvoxiPlayGames/UsbdSecPatch) (`InvoxiPlayGames`), [XInputCapsPatch](https://github.com/dispew/XInputCapsPatch) (`dispew`), [hiddriver360](https://github.com/EinTim23/hiddriver360) (`EinTim23`), and [linux-firmware](https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git).
- **Thanks:** [sebastian09781 — Blue360](https://github.com/sebastian09781/Blue360), [TommyNps — bt360-main_clone_fix](https://github.com/TommyNps/bt360-main_clone_fix-1.0), and everyone on Reddit and GitHub who tested builds and shared feedback.
- **Disclaimer:** Tested on real Xbox 360 consoles (`Slim Corona RGH` and `E Winchester ABadAvatar + XeUnshackle`), but use at your own risk — I am not responsible for any bricked or damaged consoles.

*Sorry for all the recent updates — getting everything running reliably across so many Xbox 360 consoles, controllers, and adapters takes a lot of iteration. Thank you for testing and supporting the project!*
