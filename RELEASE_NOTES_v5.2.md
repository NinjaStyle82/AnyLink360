# AnyLink 360 v5.2.0 — Release Notes`n
<img width="2720" height="1530" alt="AnyLink 360" src="https://github.com/user-attachments/assets/0f303d99-6baa-4a81-a53d-0f3ac74b238a" />

**Use modern controllers, Bluetooth or USB headsets (including 5.1 / 7.1 surround sound), keyboards, mice, and faster USB Ethernet internet on your Xbox 360.**

Works on **RGH / JTAG / RGH3**, **ABadAvatar + XeUnshackle**, and **Peer Pressure (experimental)** — with **Aurora, Omni360, FSD3**, or any other dashboard.

👉 **Download v5.2.0:** https://github.com/Tupapa2712/AnyLink360/releases/tag/v5.2.0

> **First time using Xbox 360 plugins?** Just copy **`AnyLink360_Manager.xex`** to your Xbox 360, open it, and follow the on-screen steps — it installs everything for you automatically.

---

## What You Need Before Starting

- **Bluetooth adapter *(optional)*:** Only needed if you want wireless Bluetooth controllers, headphones, or speakers. Wired controllers, 2.4 GHz wireless dongles, USB headsets, keyboards, mice, and USB Ethernet adapters all work **without** Bluetooth.
- **USB Ethernet adapter *(optional — almost 4x faster internet!)*:** Plug in a supported USB Ethernet adapter and turn it on inside the Manager for much faster wired internet.
  - **Quick tip:** Plug the USB Ethernet adapter in **at least once while the Xbox 360 is already turned on**. After that, your console will detect it automatically every time you restart.
- **USB headsets & 5.1 / 7.1 surround sound *(optional)*:** Plug in a compatible USB headset or 5.1 / 7.1 USB sound card to get stereo or full surround sound straight from your Xbox 360.
- **Old plugins:** AnyLink 360 already replaces older controller, Bluetooth, audio, and USB Ethernet plugins (`UsbdSecPatch`, `XInputCapsPatch`, `hiddriver`, `BT360` / `Blue360`, `AmpJack` `xw`/`xa`, `NetUsb360`, `CUsbEnet`). Remove those so they do not clash — **both the Xbox Manager and the Windows Installer can clean them up for you automatically**. Keep your other plugins (like Stealth servers or `xbdm`).

---

## What's New in v5.2.0

- **Install directly on your Xbox 360 (no PC needed):** Open `AnyLink360_Manager.xex` on your console and a simple step-by-step wizard (in **7 languages**) sets up your plugin, Bluetooth firmware, Aurora covers/assets, and settings automatically.
- **Manager updates:** fixed the incorrect v5.1 badge; same-version revision updates now work in the built-in updater, and an up-to-date installation shows "You have the latest version" instead of offering the update again.
- **GodStix cloud compatibility:** when the GodStix Store or its cloud game title is running, the plugin automatically pauses its optional overlay, Guide panel, voice and audio-capture hooks, then restores them after leaving. Ethernet, Bluetooth, controllers and HID stay active.
- **Complete Windows Uninstaller:** Built right into `AnyLink360_Installer.exe` — cleanly removes every trace of AnyLink 360 while leaving your dashboard and other plugins untouched.
- **Better Xbox Guide Quick Panel (7 languages):** Press the **Xbox Guide button → AnyLink 360** anytime to adjust BT Audio, USB Audio, and Mic live on a new **Xbox-green volume bar** with **D-Pad Left / Right**, disconnect all Bluetooth controllers with one click, or **open the Manager directly** without returning to the dashboard.
- **Cleaner Bluetooth audio:** Fixed random audio cuts and low background hum for smooth, clear wireless sound.
- **5.1 & 7.1 Surround Sound over USB:** Output Stereo, 5.1, or 7.1 surround audio through compatible USB sound cards and headsets, with a built-in speaker test in the Manager.
- **Cloud gaming & any dashboard:** Improved network and dashboard compatibility for **GodStix** and **NexusPlay** cloud gaming setups, with better support for **Aurora, Omni360, FSD3**, and other dashboards (including `480p` / `4:3` TVs). **The GodStix Store works, but red-ring reports when starting a cloud game are still under investigation in v5.2.0.**

---

## Compatible Controllers & Accessories

| Device | Wired (USB) | Bluetooth *(needs BT adapter)* | 2.4 GHz USB Dongle |
|---|:---:|:---:|:---:|
| **PlayStation 3** (DualShock 3 / Sixaxis) | ✅ | ✅ *(plug in by USB once to pair)* | — |
| **PlayStation 4** (DualShock 4) | ✅ *(with rumble)* | ✅ | — |
| **PlayStation 5** (DualSense / Edge) | ✅ *(with rumble)* | ✅ | — |
| **Xbox One / Xbox Series X\|S** | ✅ *(+ 3.5 mm headset)* | ✅ | ✅ *(Xbox Wireless Adapter)* |
| **Xbox 360** (Original Wired / Wireless) | ✅ | — | ✅ *(native receiver)* |
| **Original Xbox** (Duke / Controller S via adapter) | ✅ | — | — |
| **Nintendo Switch Pro Controller** | ✅ | ✅ | — |
| **8BitDo / GameSir / Flydigi / EasySMX** | ✅ | ✅ | ✅ |
| **Razer / iPega / GuliKit / Generic Pads** | ✅ | ✅ | ✅ *(selected models)* |
| **Arcade Fightsticks & Guitar Controllers** | ✅ | — | ✅ |
| **USB Keyboards & Mice** (Dashboard & Games) | ✅ | — | ✅ |
| **Headsets & Audio** (Bluetooth, **USB Stereo / 5.1 / 7.1**, Xbox 3.5 mm) | ✅ | ✅ | ✅ *(PC-mode USB audio)* |

*More model notes: [COMPATIBILITY.md](COMPATIBILITY.md).*

---

## How to Install (3 Simple Ways)

### Option 1: Directly on Your Xbox 360 — No PC Needed! *(Easiest)*

Best if your Xbox 360 is connected to the internet:

1. Download **`AnyLink360_Manager.xex`** from the [v5.2.0 Release page](https://github.com/Tupapa2712/AnyLink360/releases/tag/v5.2.0) and copy it anywhere on your Xbox 360 (hard drive or USB).
2. Open **`AnyLink360_Manager.xex`** on your Xbox 360 (from Aurora, Omni360, FSD3, or XeXMenu).
3. Follow the simple on-screen wizard: pick your language, let it detect your hack, clean any red conflicting plugins, choose a slot, and select **Install**.
4. Wait for it to finish and **restart your Xbox 360**. The installer automatically creates the final Manager inside `Apps\AnyLink 360 Manager\` (along with all covers and files) and cleans up the standalone `AnyLink360_Manager.xex` file for you.

*(Already have v4.1, v5.0, or v5.1 installed? Just open your Manager → **Settings → Update** and restart!)*

---

### Option 2: Windows Installer (+ Complete Uninstaller)

Great if you prefer setting up from Windows (works with or without internet):

1. Download **`AnyLink360_Installer.exe`** from the [v5.2.0 Release page](https://github.com/Tupapa2712/AnyLink360/releases/tag/v5.2.0) and open it on Windows 10/11 (64-bit).
2. Pick your console type (**RGH / JTAG / RGH3**, **ABadAvatar + XeUnshackle**, or **Peer Pressure**).
3. Connect by **FTP** (enter your Xbox IP; default user `xbox`, password `xbox`) or select your **Xbox drive** plugged into your PC.
   - *(Optional)* Check the **Xbox Wireless Adapter** box only if you use Microsoft's official Xbox Wireless Adapter for Windows.
4. Click **Install**, wait for it to finish, and **restart your Xbox 360**.

> **Want to completely remove AnyLink 360?** Open `AnyLink360_Installer.exe`, click the red **"Uninstall AnyLink 360"** button on the first screen, choose FTP or your drive, and confirm. Your dashboard and other plugins stay safe.

---

### Option 3: Manual Installation

1. Download your console's plugin from the [v5.2.0 Release page](https://github.com/Tupapa2712/AnyLink360/releases/tag/v5.2.0) and **rename it to `AnyLink360.xex`**:
   - **RGH / JTAG / RGH3:** `AnyLink360_RGH.xex` *(same as `AnyLink360_RGH_JTAG.xex`)*
   - **ABadAvatar + XeUnshackle:** `AnyLink360_XeUnshackle.xex`
   - **Peer Pressure (experimental):** `AnyLink360_PeerPressure.xex`
2. Copy **`AnyLink360.xex`** to the root of your drive (`Hdd1:\AnyLink360.xex`, or `Usb0:\AnyLink360.xex` if you have no internal hard drive). *(For Peer Pressure, copy it to `Hdd1:\PeerPressure\AnyLink360.xex` instead.)*
3. Extract **`AnyLink360_Manager_v5.2.zip`** to the root of the **same drive**.
4. Add AnyLink to a free plugin slot in **`launch.ini`** (after removing conflicting plugins):
   ```ini
   plugin1 = Hdd:\AnyLink360.xex
   ```
   - **ABadAvatar + XeUnshackle:** Always save `launch.ini` on your exploit USB drive (`Usb0:\launch.ini`).
   - **Peer Pressure:** Add `Plugin1 = Hdd:\PeerPressure\AnyLink360.xex` in **`pploader.ini`** instead (do not edit `launch.ini`).
5. **Restart your Xbox 360**, open **AnyLink 360 Manager**, and if you use a Bluetooth adapter go to **Settings → Firmware** to download the Bluetooth adapter files.

---

## Tested Setup & Help

Personally tested on:
- **Console:** **Xbox 360 RGH3** running **Aurora** and **Omni360**.
- **Bluetooth adapter:** **TP-Link UB500** — USB ID **`2357:0604`**.
- **USB Ethernet adapter:** **Realtek RTL8153** — USB ID **`0BDA:8153`**.

Need help or want a controller added? Open an issue at https://github.com/Tupapa2712/AnyLink360/issues with your console model, hack type, controller/adapter model, and attach **`AnyLink360.log`** (found inside `Apps\AnyLink 360\`).

---

## Support the Project

If AnyLink 360 helped you out, you can support future updates on Ko-fi starting at just $1:

☕ **https://ko-fi.com/tupapa2712**

---

## Credits

- **Created and maintained by `Tupapa2712` and `Roasted-Codes`.**
- **[AmpJack](https://github.com/Roasted-Codes/AmpJack)** (`Roasted-Codes`) — Xbox controller, headset audio, and Xbox Wireless Adapter support.
- **[NetUsb360](https://github.com/marcusisdahl/NetUsb360)** (`marcusisdahl`) and **[CUsbEnet](https://github.com/proferabg/CUsbEnet)** (`proferabg`) — USB Ethernet internet adapter support.
- **[UsbdSecPatch](https://github.com/InvoxiPlayGames/UsbdSecPatch)** (`InvoxiPlayGames`) — USB controller support on RGH/JTAG consoles.
- **[XInputCapsPatch](https://github.com/dispew/XInputCapsPatch)** (`dispew`) — controller detection support.
- **[hiddriver360](https://github.com/EinTim23/hiddriver360)** (`EinTim23`) — USB controller research.
- **[xone](https://github.com/dlundqvist/xone)** (`dlundqvist`) — Xbox One controller protocol reference.
- **[XboxTLS](https://github.com/JakobRangel/XboxTLS)** (`JakobRangel`) and **[BearSSL](https://www.bearssl.org/)** — secure updates inside the Manager.
- **[linux-firmware](https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git)** — Bluetooth adapter driver files.
- **[t240.xex / 240p Dream](https://github.com/Tupapa2712/xbox360-240p-plugin)** (`Tupapa2712`) — CRT / 240p compatibility work.
- **[Peer Pressure](https://github.com/grimdoomer/Xbox360PeerPressure)** (`grimdoomer`) and **[pploader](https://github.com/proferabg/pploader)** (`proferabg`) — experimental softmod plugin loader support.

## Special Thanks

- **[Blue360](https://github.com/sebastian09781/Blue360)** (`sebastian09781`) and **[bt360](https://github.com/TommyNps/bt360-main_clone_fix-1.0)** (`TommyNps`) — Bluetooth research and reference.
- Everyone on Reddit and GitHub who tested builds and sent logs!

---

## Disclaimer

Tested on real Xbox 360 consoles, but every console is different. **Use at your own risk.** I am not responsible for bricked consoles, NAND damage, or data loss (especially when using the experimental Peer Pressure build — always keep a backup USB stick).
