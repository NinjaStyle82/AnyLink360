# AnyLink 360
<img width="2720" height="1530" alt="Anylink" src="https://github.com/user-attachments/assets/0f303d99-6baa-4a81-a53d-0f3ac74b238a" />

**Use almost any controller, headset, or keyboard & mouse on your Xbox 360 — wired or wireless.**

AnyLink 360 lets you play with PlayStation, Xbox One/Series, GameSir, 8BitDo, Hitbox, and generic controllers — plus Bluetooth or USB headphones, Xbox controller headphone jacks, and USB keyboards & mice — on a modded Xbox 360 (**RGH / JTAG / RGH3** or **ABadAvatar + XeUnshackle**). Everything works in the dashboard, Aurora, and inside games.

> **Bluetooth is OPTIONAL:** You do **NOT** need a Bluetooth adapter if you only use wired controllers, 2.4 GHz controller dongles, Xbox controller 3.5 mm headsets, USB headsets, or keyboards & mice. *(It is normal for Bluetooth to show as OFF when no USB Bluetooth adapter is plugged in.)*

> **Remove Only Conflicting Plugins:** AnyLink 360 works in **any free slot (`plugin1`–`plugin5`)** alongside your other unrelated plugins. You **only** need to disable or remove older plugins that handle controllers, Bluetooth, or USB audio (`UsbdSecPatch`, `HIDDriver`, `BT360.xex`, `xw.xex`, `xa.xex`). Mixing those with AnyLink 360 can break stability. *(The Windows installer cleans them up for you automatically.)*

---

## Easiest Install — Windows Installer (Recommended)

Download **`AnyLink360_Installer.exe`** from the [latest Release](https://github.com/Tupapa2712/AnyLink360/releases/latest) — everything is packed inside one app (both plugins, Manager with cover art, sound presets, and 36 Bluetooth firmwares):

1. Open **`AnyLink360_Installer.exe`** on Windows.
2. Connect over **FTP** *(selected by default)*, or plug your Xbox hard drive into your PC *(your Windows `C:` drive is blocked automatically for safety)*.
3. Choose **RGH / JTAG** or **ABadAvatar + XeUnshackle**.
4. Follow the wizard — it detects your existing DashLaunch slots, removes old AnyLink/BT360 files and conflicting plugins, keeps your Aurora boot path safe, installs everything to your internal hard drive (`Hdd1:`), and updates `launch.ini`.
5. **Reboot your Xbox 360** and open **AnyLink 360 Manager**.

*(The installer also includes a **Bluetooth Dongle Firmware Tool** to pull firmware from your PC or download it online, a **Firmware-only upload** checkbox that leaves `launch.ini` and Aurora untouched, and a one-click checkbox for the **Xbox Wireless Adapter for Windows**.)*

> **Storage Warning:** Always run the plugin and Manager from your **internal hard drive (`Hdd1:`)**. Running the plugin from a USB stick or external drive is at your own risk and can cause crashes.

---

### Where Each File Goes (Two Separate Things)

| Console Type | Plugin (`AnyLink360.xex`) & Manager | DashLaunch Config (`launch.ini`) |
|---|---|---|
| **RGH / JTAG / RGH3** | Internal Hard Drive (**`Hdd1:`**) | Internal Hard Drive (**`Hdd1:\launch.ini`**) |
| **ABadAvatar + XeUnshackle** | Internal Hard Drive (**`Hdd1:`**) | **ALWAYS on your Exploit USB Drive (`Usb0:\launch.ini`)** |

- On **ABadAvatar + XeUnshackle**, keep `AnyLink360.xex` and the Manager on **`Hdd1:`**, while `launch.ini` **must** be saved on **`Usb0:`** pointing to `Hdd:\AnyLink360.xex` (avoid third-party `launch.ini` generators like `gostix`).
- Over **FTP**, `AnyLink360_Installer.exe` saves `launch.ini` cleanly to **both `Usb0:` and `Hdd1:`** automatically.

---

## Manual Install (If Not Using the Installer)

1. **Clean Install:** Delete any files and folders from earlier versions (`AnyLink360.xex`, `BT360.xex`, old `Apps\AnyLink 360*` folders, and old lines in `launch.ini`).
2. Download the right plugin from the [Releases page](https://github.com/Tupapa2712/AnyLink360/releases/latest):
   - **RGH / JTAG / RGH3:** `AnyLink360_RGH.xex`
   - **ABadAvatar + XeUnshackle:** `AnyLink360_XeUnshackle.xex`
3. Rename it to **`AnyLink360.xex`** and copy it to the root of **`Hdd1:`**.
4. Extract **`AnyLink360_Manager_v3.0.zip`** so **`Apps\AnyLink 360 Manager\`** sits on **`Hdd1:`** *(includes cover art for Aurora and other dashboards)*.
5. Add `Hdd:\AnyLink360.xex` to any free slot in **DashLaunch**, save **`launch.ini`** (`Hdd:` on RGH/JTAG, or `Usb0:` on ABadAvatar), disable conflicting controller/BT/audio plugins, and **reboot**.

---

## Compatibility

### Consoles
- **RGH / JTAG / RGH3:** Supported (including 4GB internal memory consoles).
- **ABadAvatar + XeUnshackle:** Supported (`AnyLink360_XeUnshackle.xex` on `Hdd1:` + `launch.ini` on `Usb0:`). If a Bluetooth dongle isn't picked up from cold boot on your board, wait until the console finishes booting and replug it.
- *I personally tested these builds on my **Xbox 360 Slim Corona (RGH)** and **Xbox 360 E Winchester (ABadAvatar + XeUnshackle)** — you are welcome to test them on any Xbox 360 model.*

### Controllers & Accessories

| Device / Brand | Wired / 2.4 GHz Dongle | Bluetooth | Notes |
|---|---|---|---|
| **PS3 DualShock 3** | ✅ Supported | ✅ Supported | Rumble, auto-reconnect, Player 1. |
| **PS4 DualShock 4** | ✅ Supported | ✅ Supported | Wired & BT rumble, lightbar, experimental jack audio. |
| **PS5 DualSense / Edge** | ✅ Supported | ✅ Supported | Wired & BT rumble, experimental jack audio. |
| **Xbox One / Series X\|S** | ✅ Supported | ✅ Supported | 3.5 mm headset + mic + in-game MixAmp menu via USB. |
| **Xbox Wireless Adapter for Windows** | ✅ Supported | — | Enable the firmware download box in the installer. |
| **Original Xbox Controllers** | ✅ Supported | — | Supports rumble. |
| **GameSir (G7 Pro, Super Nova, Cyclone 1/2, Nova Lite, G4 Pro)** | ✅ Supported | ✅ Supported | Tip for **G7 Pro**: set it to **1000 Hz** in the GameSir PC app and save that profile. |
| **8BitDo / Flydigi / GuliKit / iPega / ShanWan** | ✅ Supported | ✅ Supported | 2.4 GHz dongles and Bluetooth supported. |
| **Hitbox / Fightsticks (GP2040-CE, Brook, ZeroPlus)** | ✅ Supported | — | Includes a **Left Stick → D-Pad** option in Manager Remap for fighting games. |
| **PS3 Guitar Hero / Rock Band** | ✅ Supported | — | Guitars and drums supported. |
| **Nintendo Switch Pro** | ⚠️ Experimental | ⚠️ Experimental | Basic support; may need button remapping. |
| **Generic Controllers** | ✅ Supported | ✅ Supported | Guided button & stick remapping in Manager. |
| **USB Keyboard & Mouse** | ✅ Supported | — | Works in Aurora, Xbox Guide, DashLaunch, and games. |

### Audio & Bluetooth Adapters
- **Bluetooth Adapters:** Plug-and-play support with built-in firmware for popular Realtek, Broadcom, CSR, and Barrot adapters (**TP-Link UB500 / UB600**, **ASUS USB-BT500**, **UGREEN CM748 BT 5.4**, etc.) — plus a PC firmware tool inside the installer if your dongle isn't recognized out of the box. *(How many Bluetooth devices can connect at once depends on your dongle hardware; some adapters handle up to 2 at the same time.)*
- **Bluetooth Headphones & Speakers:** Game & console audio with auto-reconnect and quick forget/disconnect in the Manager.
- **USB Headsets, DACs & 2.4 GHz Wireless Headsets:** Works with USB headsets/adapters (including the Apple USB-C dongle) and 2.4 GHz dual-channel Game/Chat wireless headsets (such as the **RIG 800 HX** switched to **PC** mode).
- **Xbox Controller 3.5 mm Headset & Mic (AmpJack):** Game/chat balance, 5-band EQ, virtual surround, sidetone, noise gate, mic test, in-game MixAmp menu, and LAN Team Voice.

---

## Need Help or Want a Feature?

- **Feature request or bug report:** Open an issue on [GitHub Issues](https://github.com/Tupapa2712/AnyLink360/issues).
- **How to share your log file:**
  1. Copy **`Hdd1:\Apps\AnyLink 360\AnyLink360.log`** (and **`manager.log`** if it's a Manager issue) via FTP or PC HDD adapter.
  2. Open a [New GitHub Issue](https://github.com/Tupapa2712/AnyLink360/issues/new), mention your console model and controller/adapter, and drag & drop the log file into the box.

---

## Support the Project

If AnyLink 360 helped you out and you'd like to support future updates and bringing similar projects to **PS3, Wii U, and Original Xbox**, you can donate on Ko-fi starting at **$1**:

☕ **https://ko-fi.com/tupapa2712**

---

## Credits

*(Projects whose code or files are directly included in AnyLink 360)*

- **[AmpJack](https://github.com/Roasted-Codes/AmpJack) (`Roasted-Codes`)** — Xbox One/Series & Xbox Wireless Adapter controller and headset audio driver, MixAmp DSP, on-screen HUD, and LAN Team Voice (`AMPJACK_NOTICE.txt`).
- **[UsbdSecPatch](https://github.com/InvoxiPlayGames/UsbdSecPatch) (`InvoxiPlayGames`)** — USB controller security bypass for RGH/JTAG consoles.
- **[XInputCapsPatch](https://github.com/dispew/XInputCapsPatch) (`dispew`)** — Full controller capability reporting.
- **[hiddriver360](https://github.com/EinTim23/hiddriver360) (`EinTim23`)** — Kernel USB HID driver reference.
- **[linux-firmware](https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git)** — Official Realtek & Broadcom Bluetooth firmware files.

## Thanks

*(Community projects and people whose work helped along the way — without using code from their forks)*

- **[sebastian09781 — Blue360](https://github.com/sebastian09781/Blue360)**
- **[TommyNps — bt360-main_clone_fix](https://github.com/TommyNps/bt360-main_clone_fix-1.0)**
- Everyone on Reddit and GitHub who tested builds, shared tips, and sent logs.

---

### Disclaimer

Tested on real Xbox 360 hardware, but every console setup is different — please use this software **at your own risk**. I am not responsible for any bricked, corrupted, or damaged consoles.

*Sorry for the number of updates lately — making everything work cleanly across so many Xbox 360 models, controllers, and adapters takes constant testing. Thank you for your patience and support!*
