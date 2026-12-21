# AnyLink 360

<img width="2720" height="1530" alt="AnyLink 360" src="https://github.com/user-attachments/assets/0f303d99-6baa-4a81-a53d-0f3ac74b238a" />

**Use almost any modern controller, headset, keyboard, mouse, or USB Ethernet adapter on your Xbox 360.**

Works on **RGH / JTAG / RGH3**, **ABadAvatar + XeUnshackle**, and **Peer Pressure + pploader (experimental)**.

👉 **Download v5.0.0:** https://github.com/Tupapa2712/AnyLink360/releases/tag/v5.0.0

> **First time using Xbox 360 plugins?** No problem! Just use the **Windows Installer** below and it walks you through every step automatically.

---

## What You Need Before Starting

- **Your Xbox 360** (RGH / JTAG / RGH3, ABadAvatar + XeUnshackle, or Peer Pressure) and **Aurora** (or your favorite dashboard).
- **USB Bluetooth adapter *(optional)*:** You **only** need a USB Bluetooth dongle if you want to connect wireless Bluetooth controllers, headphones, or speakers. Wired USB controllers, 2.4 GHz wireless dongles, USB headsets, keyboards, mice, and USB Ethernet adapters all work **without** Bluetooth.
- **USB Ethernet adapter *(optional — almost 4x faster internet!)*:** If you want much faster wired internet on your Xbox 360 (nearly **4x faster** than the built-in Ethernet port), plug in a supported USB Ethernet adapter and turn it on inside the Manager.
  - **Quick tip:** Plug your USB Ethernet adapter in **at least once while the Xbox 360 is already turned on**. After that first connection, your console will detect it automatically every time you restart.
- **Remove old conflicting plugins only:** AnyLink 360 replaces older controller, Bluetooth, USB audio, and USB Ethernet plugins (`UsbdSecPatch.xex`, `hiddriver.xex`, `BT360.xex`, `xw.xex`, `xa.xex`). Disable or remove those so they do not clash. **Keep your other plugins** (like Stealth servers or `xbdm`).
- **Keep plugin & Manager together:** Put both on the same drive (`Hdd1:` recommended, or `Usb0:` if your console has no internal hard drive) and always update both together.
- **ABadAvatar + XeUnshackle:** Your `launch.ini` file must always be saved on your exploit USB drive (`Usb0:\launch.ini`). *(The Windows Installer does this for you automatically.)*

---

## Highlights & New Features in v5.0.0

- **Original Xbox (Xbox Classic) game support:** Your controllers and vibration now work in Original Xbox games too.
- **USB Ethernet internet support (almost 4x faster):** Optional wired internet via USB Ethernet adapters, powered by **NetUsb360** / **CUsbEnet**. Enable it in **Manager → Settings → `USB ETHERNET (17559)`**.
- **Reliable automatic Bluetooth startup:** Supported Bluetooth adapters now turn on automatically from a cold boot — no more unplugging and replugging every time you turn on the console — with **60 adapter driver files** included.
- **Xbox Guide Quick Panel fixed:** Press the Xbox Guide button, select **AnyLink 360**, and press **A** to manage Bluetooth, audio, and microphone settings without leaving your game.
- **Guitar Mode:** Use compatible guitar controllers easily from the Remap menu.
- **Much better stability:** Smoother Bluetooth audio + controller use, faster reconnection, USB keyboard & mouse in Aurora and games, and an updated Manager with built-in GitHub updates and 7 languages.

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
| **iPega / GuliKit / Generic USB & Bluetooth Pads** | ✅ | ✅ | ✅ *(selected models)* |
| **Arcade Fightsticks** (Hitbox / GP2040-CE / Brook) | ✅ | — | — |
| **Guitar Controllers** (PS3 Guitar Hero / Rock Band + Guitar Mode) | ✅ | — | ✅ |
| **USB Keyboards & Mice** (Dashboard, Aurora & Games) | ✅ | — | ✅ *(standard USB dongle)* |
| **Headsets & Audio** (Bluetooth Audio, USB Headsets, Xbox 3.5 mm) | ✅ | ✅ | ✅ *(PC-mode USB audio)* |

*More model-specific notes: [COMPATIBILITY.md](COMPATIBILITY.md).*

---

## How to Install or Update (3 Simple Ways)

Pick whichever method is easiest for you:

### Option 1: Windows Installer (Easiest — Recommended for Beginners)

Everything is inside one single `.exe` file — you do not need to install .NET or any extra programs.

1. Download **`AnyLink360_Installer.exe`** from the [v5.0.0 Release page](https://github.com/Tupapa2712/AnyLink360/releases/tag/v5.0.0) and open it on Windows 10/11 (64-bit).
2. Choose your console type:
   - **RGH / JTAG / RGH3**
   - **ABadAvatar + XeUnshackle**
   - **Peer Pressure + pploader (experimental)**
3. Choose where to get the files:
   - **Local files included in this installer (offline)** — installs everything right away with no internet needed (including all 60 Bluetooth adapter files).
   - **Latest version from GitHub** — downloads the newest version automatically.
4. Connect to your Xbox 360:
   - **Via FTP (network):** Enter your Xbox IP address (default user: `xbox`, password: `xbox`).
   - **Drive mounted on this PC:** Pick your Xbox hard drive or USB drive connected to your computer.
5. Check the summary screen:
   - If you already had an older version of AnyLink, it updates in place and **keeps your saved settings**.
   - Conflicting old plugins are marked in red so the installer can clean them up for you.
   - It automatically picks your existing AnyLink slot or the first empty slot — it never deletes your other plugins.
   - *(Optional)* If you use Microsoft's official **Xbox Wireless Adapter for Windows**, check its box so the installer sets it up for you automatically.
6. Click **Install**, wait for it to finish, and **restart your Xbox 360**.
7. Open **Aurora → AnyLink 360 Manager**. A green bar at the top means everything is ready!

---

### Option 2: Update Directly from Your Xbox 360 (Built-in Manager Updater)

Already have **AnyLink 360 v4.1 or newer** installed and internet on your Xbox 360? You do not need a PC:

1. Open **AnyLink 360 Manager** on your Xbox 360.
2. Go to **Settings → `ACTUALIZAR (GITHUB)`** and press **A**.
3. Wait while it downloads and installs v5.0.0 automatically.
4. **Restart your Xbox 360** when prompted.
5. **Coming from v4.1?** After restarting, open the new v5.0 Manager, go to **Settings → `FIRMWARE (GITHUB)`**, press **A** to install the new 60-file Bluetooth adapter pack, and restart once more.

---

### Option 3: Manual Installation (Copy Files Yourself)

Use this if you prefer copying files by hand over FTP or USB.

#### For RGH / JTAG / RGH3 and ABadAvatar + XeUnshackle
1. Download the plugin file for your console from the [v5.0.0 Release page](https://github.com/Tupapa2712/AnyLink360/releases/tag/v5.0.0) and **rename it to `AnyLink360.xex`**:
   - **RGH / JTAG / RGH3:** download `AnyLink360_RGH.xex` → rename to `AnyLink360.xex` (`AnyLink360_RGH_JTAG.xex` is the exact same file).
   - **ABadAvatar + XeUnshackle:** download `AnyLink360_XeUnshackle.xex` → rename to `AnyLink360.xex`.
2. Copy **`AnyLink360.xex`** to the main folder (root) of your drive: `Hdd1:\AnyLink360.xex` *(or `Usb0:\AnyLink360.xex` if you have no internal hard drive)*.
3. Download **`AnyLink360_Manager_v5.0.zip`** and extract it to the main folder (root) of the **same drive** (`Hdd1:\` or `Usb0:\`).
4. Open DashLaunch (or edit `launch.ini`) and add AnyLink to any free plugin slot (after removing conflicting plugins like `UsbdSecPatch` / `hiddriver` / `BT360`):
   ```ini
   plugin1 = Hdd:\AnyLink360.xex
   ```
   *(If you installed on USB instead of a hard drive, use `Usb0:\AnyLink360.xex`.)*
5. **ABadAvatar + XeUnshackle only:** Make sure `launch.ini` is saved on your exploit USB drive (`Usb0:\launch.ini`).
6. **Restart your Xbox 360** and open **AnyLink 360 Manager** from Aurora.
7. *(Optional — only if you use a Bluetooth adapter)* Open **Settings → `FIRMWARE (GITHUB)`** inside the Manager and press **A** to download all 60 Bluetooth adapter files, then restart.

#### For Peer Pressure + pploader (Experimental)
1. Download `AnyLink360_PeerPressure.xex` and **rename it to `AnyLink360.xex`**.
2. Copy it to `Hdd:\PeerPressure\AnyLink360.xex`.
3. Extract `AnyLink360_Manager_v5.0.zip` to `Hdd1:\`.
4. Add `Plugin1 = Hdd:\PeerPressure\AnyLink360.xex` (or any free `Plugin1`–`Plugin5` slot) inside **`pploader.ini`**. **Do not edit `launch.ini`.**
5. Restart your Xbox 360. *(Peer Pressure and pploader must already be installed first.)*

---

## Quick Tips

- **Pairing a PS3 controller over Bluetooth:** With your Bluetooth adapter plugged in, connect the PS3 controller by USB cable once, wait a few seconds, unplug the cable, and press the **PS** button.
- **Using a USB Ethernet adapter:** Enable **`USB ETHERNET (17559)`** in Manager Settings and restart. Plug the adapter in **at least once while the Xbox 360 is already turned on** — after that, it will be detected automatically every time you restart.
- **PS4 / PS5 controller headphone jack over USB:** Turned off by default so controllers stay rock-solid. You can turn it on anytime in **Manager → Settings → `DS4/PS5 USB AUDIO`**.

---

## Tested Setup & Need Help?

Personally tested on:
- **Consoles:** **Xbox 360 Slim Corona (RGH)** and **Xbox 360 E Winchester (ABadAvatar + XeUnshackle)** *(plus community testing on Peer Pressure and USB-only Slim consoles)*.
- **Bluetooth adapter:** **TP-Link UB500 / UB500 Plus / UB600** (Realtek RTL8761BU).
- **USB Ethernet adapter:** **Realtek RTL8153** Gigabit USB Ethernet adapter.

Every Xbox 360 model, Bluetooth dongle, USB Ethernet adapter, and controller can behave a little differently — feel free to test on whatever setup you have!

- **Manager says the plugin is not active?** Restart the console, make sure `AnyLink360.xex` and the Manager are on the same drive, and check `launch.ini` (`Usb0:\launch.ini` for ABadAvatar).
- **Need help or want to request a controller?** Open an issue at https://github.com/Tupapa2712/AnyLink360/issues with your console model, hack type, controller/adapter model, and attach **`AnyLink360.log`** (found inside `Apps\AnyLink 360\` on the drive where AnyLink is installed).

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
