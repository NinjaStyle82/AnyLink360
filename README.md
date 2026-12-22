# AnyLink 360

<img width="2720" height="1530" alt="AnyLink 360" src="https://github.com/user-attachments/assets/0f303d99-6baa-4a81-a53d-0f3ac74b238a" />

**Use almost any modern controller, headset, 5.1/7.1 USB sound card, keyboard, mouse, or USB Ethernet adapter on your Xbox 360.**

Works on **RGH / JTAG / RGH3**, **ABadAvatar + XeUnshackle**, and **Peer Pressure + pploader (experimental)** — with **Aurora, Omni360, FSD3, Stock Dashboard**, or any custom dashboard.

👉 **Download v5.1.0:** https://github.com/Tupapa2712/AnyLink360/releases/tag/v5.1.0

> **First time using Xbox 360 plugins?** No problem! Just copy and open **AnyLink 360 Manager** on your Xbox 360 (or run the **Windows Installer** on PC) and the step-by-step wizard sets up everything for you automatically.

---

## What You Need Before Starting

- **Your Xbox 360** (RGH / JTAG / RGH3, ABadAvatar + XeUnshackle, or Peer Pressure) with **Aurora, Omni360, FSD3**, or any dashboard.
- **USB Bluetooth adapter *(optional)*:** You **only** need a USB Bluetooth dongle if you want wireless Bluetooth controllers, headphones, or speakers. Wired USB controllers, 2.4 GHz wireless dongles, USB headsets/5.1 DACs, keyboards, mice, and USB Ethernet adapters all work **without** Bluetooth.
- **USB Ethernet adapter *(optional — almost 4x faster internet!)*:** Plug in a supported USB Ethernet adapter and enable it inside the Manager for nearly **4x faster** wired internet than the built-in Xbox 360 port.
  - **Quick tip:** Plug your USB Ethernet adapter in **at least once while the Xbox 360 is already turned on**. After that first connection, your console detects it automatically every time you restart.
- **USB Audio / 5.1 Surround DAC or Headset *(optional)*:** Plug in any UAC 1.0 USB headset, DAC, or **5.1 / 7.1 USB sound card** to route Xbox 360 game audio (Stereo, 5.1, or 7.1 surround) straight through USB — complete with a built-in speaker channel test in the Manager.
- **Remove old conflicting plugins only:** Because AnyLink 360 already integrates these features, remove older plugins that would clash: `UsbdSecPatch.xex`, `XInputCapsPatch.xex`, `hiddriver.xex`, `BT360.xex` (Blue360), `xw.xex` / `xa.xex` (AmpJack), `NetUsb360.xex`, and `CUsbEnet.xex`. **Keep your other plugins** (like Stealth servers or `xbdm`). *(Both the Manager wizard and PC Installer highlight and remove conflicts for you automatically!)*
- **ABadAvatar + XeUnshackle:** Your `launch.ini` file must always be saved on your exploit USB drive (`Usb0:\launch.ini`). *(Handled automatically by both the Manager wizard and the PC Installer.)*

---

## Highlights & New Features in v5.1.0

- **Install Everything Directly on Your Xbox 360 (No PC Needed!):** Just copy and open **AnyLink 360 Manager** on your console. Its built-in setup wizard (in all **7 languages**, auto-scaled for every TV/CRT resolution including `480p 4:3`) detects your hack type, flags conflicting plugins in red and removes them for you, lets you pick your slot, installs the right plugin + 60 Bluetooth adapter files from GitHub, and updates `launch.ini` / `pploader.ini` automatically! *(Note: only Microsoft's official Xbox Wireless Adapter `02FE`/`02E6` firmware still uses the PC Installer.)*
- **Complete PC Uninstaller:** Built right into `AnyLink360_Installer.exe` — removes every single trace of AnyLink 360 (plugin, Manager, settings, firmwares, logs, Aurora covers, and `launch.ini`/`pploader.ini` entries) via FTP or direct drive, while keeping your dashboard (`Default =`) and all other plugins safe.
- **Upgraded Xbox Guide Quick Panel (7 Languages):**
  - **Live visual volume slider bar** for Sound and Microphone — just press **D-Pad Left / Right** (or Left Stick / LB / RB) to slide smoothly in real time without closing the dialog.
  - **One-click "Disconnect BT Pads"** button right inside **Guide → AnyLink 360 → Bluetooth**.
  - Fully translated into all 7 languages (English, Spanish, Portuguese, French, Russian, Polish, German).
- **Cleaner, Dropout-Free Bluetooth Audio:** Eliminated sporadic audio dropouts and low background electrical hum for smooth, clear wireless sound.
- **Native 5.1 / 7.1 Surround Sound over USB Audio:** Output true **Stereo (2.0), 5.1, or 7.1 surround sound** through compatible USB audio adapters, DACs, and gaming headsets (configurable in **Manager → Audio** with a per-channel test).
- **Cloud Gaming & Universal Dashboard Compatibility:** Fixed Red Ring freezes when playing cloud games on **GodStix** and **NexusPlay**, and verified full compatibility across **Aurora, Omni360, FSD3, Stock Dashboard**, and other custom dashboards.

---

## Controller & Accessory Compatibility

| Controller / Device | Wired (USB Cable) | Bluetooth (Needs BT Adapter) | 2.4 GHz USB Dongle |
|---|:---:|:---:|:---:|
| **PlayStation 3** (DualShock 3 / Sixaxis) | ✅ | ✅ *(pair via USB once)* | — |
| **PlayStation 4** (DualShock 4) | ✅ *(with rumble)* | ✅ | — |
| **PlayStation 5** (DualSense / DualSense Edge) | ✅ *(with rumble)* | ✅ | — |
| **Xbox One / Xbox Series X\|S** | ✅ *(+ 3.5 mm headset)* | ✅ | ✅ *(Xbox Wireless Adapter)* |
| **Xbox 360** (Original Wired / Wireless) | ✅ | — | ✅ *(native receiver)* |
| **Original Xbox** (Duke / Controller S via adapter) | ✅ | — | — |
| **Nintendo Switch Pro Controller** | ✅ | ✅ | — |
| **8BitDo** (Pro 2, Pro 3, Ultimate, SN30, etc.) | ✅ | ✅ | ✅ |
| **GameSir** (Cyclone 1/2, Super Nova, Nova Lite, G4 Pro, G7 Pro) | ✅ | ✅ | ✅ |
| **Flydigi** (Vader 4 Pro, Direwolf 4, Apex) | ✅ | ✅ | ✅ *(DInput mode)* |
| **Razer** (Wolverine V2, etc.) | ✅ | — | — |
| **EasySMX / iPega / GuliKit / Generic Pads** | ✅ | ✅ | ✅ *(selected models)* |
| **Arcade Fightsticks** (Hitbox / GP2040-CE / Brook) | ✅ | — | — |
| **Guitar Controllers** (PS3 Guitar Hero / Rock Band + Guitar Mode) | ✅ | — | ✅ |
| **USB Keyboards & Mice** (Dashboard, Aurora & Games) | ✅ | — | ✅ *(standard USB dongle)* |
| **Audio & Headsets** (Bluetooth Audio, **USB Stereo / 5.1 / 7.1 DACs**, Xbox 3.5 mm) | ✅ | ✅ | ✅ *(PC-mode USB audio)* |

*More model-specific notes: [COMPATIBILITY.md](COMPATIBILITY.md).*

---

## How to Install, Update, or Uninstall (3 Simple Ways)

Pick whichever method is easiest for you:

### Option 1: Directly on Your Xbox 360 — Only the Manager Needed! (Easiest)

If your Xbox 360 has internet, you do **not** need the PC installer at all:

1. Download **`AnyLink360_Manager.xex`** (or **`AnyLink360_Manager_v5.1.zip`**) from the [v5.1.0 Release page](https://github.com/Tupapa2712/AnyLink360/releases/tag/v5.1.0) and copy it to your Xbox 360 (hard drive or USB).
2. Open **AnyLink 360 Manager** on your Xbox 360 (from Aurora, Omni360, FSD3, or XeXMenu).
3. Follow the on-screen 5-step wizard:
   - Pick your **language** (7 languages).
   - Confirm your **hack type** (auto-detected).
   - Remove any **red conflicting plugins** with one button press (`X`) and choose your plugin slot.
   - Choose **Install** — the Manager automatically installs itself to `Apps\AnyLink 360 Manager\`, downloads and verifies the right plugin + all 60 Bluetooth adapter files + Aurora covers/assets (`aurora_assets`, `nxeart`, `xw.presets`), and updates `launch.ini` / `pploader.ini`!
4. **Restart your Xbox 360.** A green bar at the top of the Manager confirms everything is active!

*(Already have **v4.1 or v5.0** installed? Just open the Manager → **Settings → `UPDATE (GITHUB)`** and restart — it updates automatically!)*

---

### Option 2: Automatic Windows Installer (+ Complete Uninstaller)

Everything is inside one single `.exe` file — no .NET or extra downloads required.

1. Download **`AnyLink360_Installer.exe`** from the [v5.1.0 Release page](https://github.com/Tupapa2712/AnyLink360/releases/tag/v5.1.0) and open it on Windows 10/11 (64-bit).
2. Choose your console type (**RGH / JTAG / RGH3**, **ABadAvatar + XeUnshackle**, or **Peer Pressure + pploader**).
3. Choose **Latest version from GitHub** or **Local files included in this installer (offline)** (includes all 60 Bluetooth files without internet).
4. *(Optional)* Check the **Xbox Wireless Adapter** box if you use Microsoft's official `02FE` / `02E6` wireless dongle.
5. Connect via **FTP** (enter your Xbox IP; default user `xbox`, password `xbox`) or pick your **Xbox drive** mounted on your PC.
6. Click **Install**, wait for it to finish, and **restart your Xbox 360**.

> **Want to completely remove AnyLink 360?** Open `AnyLink360_Installer.exe`, click the red **"Uninstall AnyLink 360"** button on the first screen, pick FTP or your drive, and confirm. It removes every file, config, log, cover, and `launch.ini` / `pploader.ini` entry while leaving your dashboard and other plugins untouched.

---

### Option 3: Manual Installation (Copy Files Yourself)

#### For RGH / JTAG / RGH3 and ABadAvatar + XeUnshackle
1. Download the plugin file for your console from the [v5.1.0 Release page](https://github.com/Tupapa2712/AnyLink360/releases/tag/v5.1.0) and **rename it to `AnyLink360.xex`**:
   - **RGH / JTAG / RGH3:** download `AnyLink360_RGH.xex` → rename to `AnyLink360.xex` (`AnyLink360_RGH_JTAG.xex` is identical).
   - **ABadAvatar + XeUnshackle:** download `AnyLink360_XeUnshackle.xex` → rename to `AnyLink360.xex`.
2. Copy **`AnyLink360.xex`** to the root of your drive: `Hdd1:\AnyLink360.xex` *(or `Usb0:\AnyLink360.xex` if you have no internal hard drive)*.
3. Extract **`AnyLink360_Manager_v5.1.zip`** to the root of the **same drive** (`Hdd1:\` or `Usb0:\`).
4. In DashLaunch / `launch.ini`, remove conflicting plugins and add AnyLink to any free slot:
   ```ini
   plugin1 = Hdd:\AnyLink360.xex
   ```
   *(On **ABadAvatar + XeUnshackle**, always save `launch.ini` on `Usb0:\launch.ini`.)*
5. **Restart your Xbox 360** and open **AnyLink 360 Manager**.
6. *(Optional — for Bluetooth adapters)* Open **Settings → `FIRMWARE (GITHUB)`** inside the Manager to download all 60 Bluetooth adapter files, then restart.

#### For Peer Pressure + pploader (Experimental)
1. Download `AnyLink360_PeerPressure.xex`, **rename it to `AnyLink360.xex`**, and copy it to `Hdd:\PeerPressure\AnyLink360.xex`.
2. Extract `AnyLink360_Manager_v5.1.zip` to `Hdd1:\`.
3. Add `Plugin1 = Hdd:\PeerPressure\AnyLink360.xex` (or any free slot) to **`pploader.ini`**. **Do not edit `launch.ini`.**
4. Restart your Xbox 360. *(Peer Pressure and pploader must be installed first.)*

---

## Quick Tips

- **USB 5.1 / 7.1 Surround Sound:** Plug in your UAC 1.0 USB sound card/DAC, open **Manager → Audio**, switch USB channels to **5.1** or **7.1**, and run the built-in **Channel Test** to verify every speaker.
- **Xbox Guide Quick Panel:** Press the **Xbox Guide button → AnyLink 360** anytime (even mid-game!) to slide Sound/Mic volume with **D-Pad Left / Right** or disconnect Bluetooth controllers with one click.
- **Pairing a PS3 controller over Bluetooth:** With your Bluetooth adapter plugged in, connect the PS3 controller by USB cable once, wait a few seconds, unplug it, and press the **PS** button.
- **Using a USB Ethernet adapter:** Enable **`USB ETHERNET (17559)`** in Manager Settings and restart. Plug the adapter in **at least once while the Xbox 360 is already turned on** — after that, it is detected automatically on every restart.
- **PS4 / PS5 controller headphone jack over USB:** Off by default so controllers stay rock-solid. Enable anytime in **Manager → Settings → `DS4/PS5 USB AUDIO`**.

---

## Tested Setup & Need Help?

Personally tested on:
- **Consoles:** **Xbox 360 Slim Corona (RGH)** and **Xbox 360 E Winchester (ABadAvatar + XeUnshackle)** running **Aurora** and **Omni360** *(plus community testing on Peer Pressure and USB-only Slim consoles)*.
- **Bluetooth adapter:** **TP-Link UB500 / UB500 Plus / UB600** (Realtek RTL8761BU).
- **USB Ethernet adapter:** **Realtek RTL8153** Gigabit USB Ethernet adapter.

Every Xbox 360 model, dashboard, adapter, and controller can behave a little differently — feel free to test on whatever setup you have!

- **Need help or want to request a controller?** Open an issue at https://github.com/Tupapa2712/AnyLink360/issues with your console model, hack type, dashboard, controller/adapter model, and attach **`AnyLink360.log`** (inside `Apps\AnyLink 360\`).

---

## Support the Project

If AnyLink 360 helped you out, you can support future updates on Ko-fi starting at just $1:

☕ **https://ko-fi.com/tupapa2712**

---

## Credits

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

Tested on real Xbox 360 consoles, but every console is different. **Use at your own risk.** I am not responsible for bricked consoles, NAND damage, or data loss (especially when using the experimental Peer Pressure + pploader build — always keep a backup USB stick).
