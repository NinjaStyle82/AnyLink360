# AnyLink 360 v3.0

**One download for almost any controller, headset, or keyboard & mouse on your Xbox 360 — wired or wireless.**

Works on **RGH / JTAG** consoles and **ABadAvatar + XeUnshackle**.

> **Bluetooth is OPTIONAL.** You do **NOT** need a Bluetooth adapter if you don't plan to use Bluetooth. Wired USB controllers, 2.4 GHz USB controller dongles, Xbox controller 3.5 mm headsets, USB audio headsets/DACs, and USB keyboards & mice all work with **no Bluetooth adapter**.

> **IMPORTANT — All-in-One Plugin (Disable or Remove Old Plugins):**
> **AnyLink 360 is an all-in-one solution** that already includes and replaces **`UsbdSecPatch`**, **`HIDDriver`**, and **any other plugin related to Bluetooth, USB audio, controllers, keyboards, or mice** (`xw.xex`, `xa.xex`, `BT360.xex`, etc.).
> It is **strongly recommended (practically mandatory)** to **disable or remove all of those older plugins in DashLaunch** to make sure everything works properly — **proper operation and stability are NOT guaranteed** if you mix external plugins with AnyLink 360. *(The automatic Windows installer handles this for you.)*

---

## Easiest Way to Install (Automatic Installer)

1. Download **`AnyLink360_Installer.exe`** below.
2. Connect your Xbox 360 internal hard drive (`Hdd1:`) to your PC, or connect over **FTP**.
3. Pick your console type (**RGH / JTAG** or **ABadAvatar + XeUnshackle**) and click through the wizard.
4. The installer automatically **deletes old AnyLink / BT360 files and settings**, removes conflicting plugins, installs everything to `Hdd1:`, and updates `launch.ini` (over **FTP**, ABadAvatar + XeUnshackle automatically writes `Usb0:\launch.ini`).
5. **Reboot your console** and open **AnyLink 360 Manager**.

*(Prefer manual install? First delete all old AnyLink/BT360 files, rename `AnyLink360_RGH.xex` or `AnyLink360_XeUnshackle.xex` to `AnyLink360.xex` on `Hdd1:`, extract `AnyLink360_Manager_v3.0.zip` to `Hdd1:`, add `AnyLink360.xex` in DashLaunch, and reboot.)*

> **Important Storage Warning:** Install and test everything on the **internal hard drive (`Hdd1:`)**. Running the plugin from a USB flash drive or external drive is **at your own risk** and may cause console crashes.

### Where Each File Goes (Don't Mix These Up!)

| Console Type | Where `AnyLink360.xex` & Manager go | Where `launch.ini` (DashLaunch) must be saved |
|---|---|---|
| **RGH / JTAG** | Internal Hard Drive (**`Hdd1:`**) | Internal Hard Drive (**`Hdd1:\launch.ini`**) |
| **ABadAvatar + XeUnshackle** | Internal Hard Drive (**`Hdd1:`**) | Exploit USB Drive (**`Usb0:\launch.ini`**) — pointing to `Hdd:\AnyLink360.xex` |

> **Important for ABadAvatar + XeUnshackle:** Keep `AnyLink360.xex` and the Manager on **`Hdd1:`**, but make sure **`launch.ini`** is saved on **`Usb0:\launch.ini`** (in DashLaunch: press **RB**, select **`Usb0:`**, press **X** to save). If the Manager says **"Plugin on disk - reboot console"**, verify `Usb0:\launch.ini` and try `AnyLink360.xex` in **`plugin1`** without other plugins (`AutoDNS`, `Xbdm`, `JRPC2`).

---

## Compatibility Summary

| Category | Supported Devices |
|---|---|
| **Consoles** | Xbox 360 **RGH / JTAG** & **ABadAvatar + XeUnshackle** (incl. **4GB `IntMu:`** consoles) |
| **Controllers (Wired & 2.4 GHz)** | PS3, PS4 (incl. `054C:05C5`), PS5 DualSense / Edge, Xbox One / Series X\|S, Original Xbox, Xbox Wireless Adapter (`02FE`/`02E6`), GameSir (Cyclone 1/2, Super Nova Pro, Nova Lite, G4 Pro), 8BitDo (2.4G / Ultimate / Pro), Flydigi, GuliKit Hyperlink 2, iPega PG-9218 / ShanWan, Hitbox / Fightsticks (GP2040-CE, Brook, ZeroPlus), PS3 Guitar Hero / Rock Band, generic XInput / DInput pads, Switch Pro *(experimental)* |
| **Controllers (Bluetooth)** | PS3 DualShock 3, PS4 DualShock 4, PS5 DualSense, Xbox One/Series (BLE), GameSir, 8BitDo, Flydigi, iPega, generic HID pads |
| **Bluetooth Adapters (Optional)** | Realtek RTL8761B/BUV (**TP-Link UB500, UB600, ASUS USB-BT500**), Broadcom, CSR, and **Barrot** (incl. **UGREEN CM748 BT 5.4 `33FA:0010`**) — BT 4.0 to 5.4, 36 firmwares bundled |
| **Audio** | Xbox controller 3.5 mm headset & mic + MixAmp HUD (`Share` + D-Pad/bumpers), Bluetooth A2DP headphones/speakers, USB audio headsets/DACs & **2.4 GHz UAC 1.0 wireless headsets** (**incl. Apple USB-C to 3.5 mm & RIG 800 HX in PC mode**), PS4/PS5 jack audio *(experimental)* |
| **Keyboard & Mouse** | Wired & wireless USB keyboards and mice in **Aurora, Xbox Guide, DashLaunch, and all games** |

> **Console Testing Note:** I personally tested these builds on my own consoles (**Xbox 360 Slim Corona RGH** and **Xbox 360 E Winchester with ABadAvatar + XeUnshackle**), but feel free to test them on whatever Xbox 360 model or motherboard revision you have — and open an issue with your log if you run into anything!

---

## What's New & Fixed in v3.0

Every bug reported on **Reddit** and **GitHub** for earlier versions was reviewed and addressed in this release:

### New Features
- **Standalone Automatic Windows Installer (`AnyLink360_Installer.exe`)** with everything packed inside — including an optional checkbox to download official **Xbox Wireless Adapter for Windows** firmware from Microsoft, plus a built-in **Bluetooth Dongle Firmware Tool** (extract firmware directly from a dongle plugged into your PC's Windows drivers, download Realtek/Broadcom firmware online, or load a custom `.hcd`/`.bin` file automatically for any adapter).
- **Xbox One / Series Headset Audio & MixAmp HUD (AmpJack):** Full 3.5 mm headset + mic support with Game/Chat balance, 5-band EQ, 5.1 virtual surround, sidetone, noise gate, mic test, LAN Team Voice, and **Xbox Wireless Adapter for Windows** support.
- **36 Bluetooth adapter firmwares built in + UGREEN CM748 BT 5.4:** Plug-and-play support for **TP-Link UB500**, **TP-Link UB600**, **ASUS USB-BT500**, **UGREEN CM748 (Barrot BR8554 `33FA:0010`)**, and other Realtek/Broadcom dongles that previously failed to scan.
- **2.4 GHz UAC 1.0 wireless headsets (Game/Chat dual-channel):** Fixed UAC 1.0 parsing and multi-Feature-Unit unmuting for headsets like the **Plantronics/Nacon RIG 800 HX** (in `PC` mode).
- **2.4 GHz dongles & new controllers:** GameSir Cyclone 1/2, Super Nova Pro, GuliKit Hyperlink 2, iPega PG-9218, Flydigi, Hitbox/GP2040-CE, PS3 Guitar Hero/Rock Band, and Original Xbox pads.
- **USB Keyboard & Mouse everywhere:** Works in **Aurora and all games**, not just the Xbox Guide and DashLaunch.
- **7 languages (defaults to English):** English, Spanish, Portuguese, French, Russian, Polish, and German.
- **Universal crisp cover art:** Stored right inside the Manager folder (`nxeart` + fixed Aurora assets) so covers work in Aurora, FSD3, NXE, Series360, and XeXMenu.

### Bugs Fixed
- **Fixed PS4 & PS5 wired vibration (rumble)** — works reliably over USB and Bluetooth (including PS4 `0x054C:0x05C5` and latest DualSense firmware).
- **Fixed all stability issues reported on v1.x / v2.0:** E71 errors, red lights, Wi-Fi lockouts, USB storage lockouts, plug-in freezes, Hitbox reboots, ABadAvatar + XeUnshackle 1–2 minute freezes, Xbox Series USB-C Guide button drops, 4GB `IntMu:` saves, and Manager "plugin not detected" save errors.

---

## Feedback & Troubleshooting Logs

- **Want a new feature or controller supported?** Open a [GitHub Issue](https://github.com/Tupapa2712/AnyLink360/issues) and let me know!
- **Still having a problem after a clean install?** Please grab your plugin log from **`Hdd1:\Apps\AnyLink 360\AnyLink360.log`** (and Manager log from **`Hdd1:\Apps\AnyLink 360\manager.log`**) over FTP or PC HDD adapter and attach it to a [GitHub Issue](https://github.com/Tupapa2712/AnyLink360/issues/new) so I can fix it fast.

---

## Credits

*(Code and firmware directly used in AnyLink 360)*
- **[AmpJack](https://github.com/Roasted-Codes/AmpJack) (`Roasted-Codes`)** — Wired Xbox GIP & MT76 wireless adapter driver, 3.5 mm headset/mic audio, MixAmp DSP, EQ, 5.1 surround, HUD & Team Voice (`AMPJACK_NOTICE.txt`).
- **[UsbdSecPatch](https://github.com/InvoxiPlayGames/UsbdSecPatch) (`InvoxiPlayGames`)**
- **[XInputCapsPatch](https://github.com/dispew/XInputCapsPatch) (`dispew`)**
- **[hiddriver360](https://github.com/EinTim23/hiddriver360) (`EinTim23`)**
- **[linux-firmware](https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git)** (Realtek & Broadcom BT firmware)

## Thanks

*(Community research & references — no fork code used)*
- **[sebastian09781 — Blue360](https://github.com/sebastian09781/Blue360)**
- **[TommyNps — bt360-main_clone_fix](https://github.com/TommyNps/bt360-main_clone_fix-1.0)**
- Everyone on **GitHub** and **Reddit** who shared logs and tested builds.

---

## Support & Disclaimer

If you enjoy AnyLink 360 and want to support bringing tools like this to **PS3, Wii U, and Original Xbox**: ☕ **https://ko-fi.com/tupapa2712**

Tested on real Xbox 360 hardware, **use at your own risk** — the developer is not responsible for bricked or damaged consoles.

*Sorry for all the recent updates — making sure AnyLink 360 works cleanly across as many Xbox 360 models, controllers, and adapters as possible takes a lot of work. Thanks for sticking with me!*
