# AnyLink 360 v5.1.0

**AnyLink 360 v5.1.0** lets you set up everything straight from your Xbox 360 without a PC, makes Bluetooth and USB 5.1/7.1 audio sound great, upgrades the Xbox Guide quick panel with a live Xbox-green volume bar and direct Manager shortcut, and adds a complete Windows uninstaller. Works on **RGH / JTAG / RGH3**, **ABadAvatar + XeUnshackle**, and **Peer Pressure (experimental)** with **Aurora, Omni360, FSD3**, or any custom dashboard.

### What's New
- **Install right from your Xbox 360 (no PC needed):** Copy and open **`AnyLink360_Manager.xex`** on your console. Its built-in 7-language wizard detects your hack, cleans up old conflicting plugins, downloads your plugin + Bluetooth drivers + lightweight Aurora covers, creates the final Manager inside `Apps\AnyLink 360 Manager\`, and automatically removes the standalone installer `.xex` when done so you never end up with duplicates.
- **Complete Windows Uninstaller:** Built right into `AnyLink360_Installer.exe` — cleanly removes every trace of AnyLink 360 over FTP or direct drive without touching your dashboard or other plugins.
- **Upgraded Xbox Guide Quick Panel (7 languages):** Press **Xbox Guide → AnyLink 360** anytime to adjust **BT Audio, USB Audio, and Mic** live on a new **Xbox-green volume bar** with **D-Pad Left / Right**, disconnect all Bluetooth controllers with one click, or **Open Manager** directly without leaving your game or returning to the dashboard.
- **Cleaner Bluetooth Audio & USB 5.1 / 7.1 Surround Sound:** Fixed random Bluetooth audio cuts and low background hum — plus enjoy Stereo, **5.1, or 7.1 surround sound** through compatible USB headsets and sound cards.
- **Cloud Gaming & Any Dashboard:** Fixed red-ring freezes in **GodStix** and **NexusPlay** cloud gaming and improved compatibility across **Aurora, Omni360, FSD3**, and `480p` / `4:3` TVs.

### Before You Start
- **Bluetooth adapter *(optional)*:** Only needed for wireless Bluetooth controllers or Bluetooth headphones/speakers. Wired controllers, 2.4 GHz dongles, USB headsets/5.1 sound cards, keyboards, mice, and USB Ethernet adapters all work without Bluetooth.
- **USB Ethernet adapter *(optional — almost 4x faster internet!)*:** Turn on `USB ETHERNET` in Manager Settings and plug the adapter in **at least once while the Xbox 360 is already turned on**. After that, your console detects it automatically on every restart.
- **Old plugins:** AnyLink 360 replaces older controller, Bluetooth, audio, and USB Ethernet plugins (`UsbdSecPatch`, `XInputCapsPatch`, `hiddriver`, `BT360` / `Blue360`, `AmpJack` `xw`/`xa`, `NetUsb360`, `CUsbEnet`). Both the Xbox Manager and the Windows Installer can remove them for you automatically.

---

### How to Install (3 Simple Ways)

#### Option 1: Directly on Your Xbox 360 — No PC Needed! *(Easiest)*
Best if your Xbox 360 is connected to the internet:
1. Download **`AnyLink360_Manager.xex`** below and copy it anywhere on your Xbox 360 (hard drive or USB).
2. Open **`AnyLink360_Manager.xex`** on your Xbox 360 (from Aurora, Omni360, FSD3, or XeXMenu).
3. Follow the on-screen wizard: pick your language, let it detect your hack, clean any red conflicting plugins, choose a slot, and select **Install**.
4. Wait for it to finish and **restart your Xbox 360**. It automatically creates the final Manager inside `Apps\AnyLink 360 Manager\` (with all covers and files) and deletes the standalone `AnyLink360_Manager.xex` for you.

*(Already have v4.1 or v5.0 installed? Just open your Manager → **Settings → Update** and restart!)*

#### Option 2: Windows Installer (+ Complete Uninstaller)
Great if you prefer setting up from Windows (works with or without internet):
1. Download **`AnyLink360_Installer.exe`** below and open it on Windows 10/11 (64-bit).
2. Pick your console type (**RGH / JTAG / RGH3**, **ABadAvatar + XeUnshackle**, or **Peer Pressure**).
3. Connect by **FTP** (enter your Xbox IP; default user `xbox`, password `xbox`) or select your **Xbox drive** plugged into your PC.
   - *(Optional)* Check the **Xbox Wireless Adapter** box only if you use Microsoft's official Xbox Wireless Adapter for Windows.
4. Click **Install**, wait for it to finish, and **restart your Xbox 360**.

> **Want to completely remove AnyLink 360?** Open `AnyLink360_Installer.exe`, click the red **"Uninstall AnyLink 360"** button on the first screen, choose FTP or your drive, and confirm. Your dashboard and other plugins stay safe.

#### Option 3: Manual Installation
1. Download your console's plugin below and **rename it to `AnyLink360.xex`**:
   - **RGH / JTAG / RGH3:** `AnyLink360_RGH.xex` *(same as `AnyLink360_RGH_JTAG.xex`)*
   - **ABadAvatar + XeUnshackle:** `AnyLink360_XeUnshackle.xex`
   - **Peer Pressure (experimental):** `AnyLink360_PeerPressure.xex`
2. Copy **`AnyLink360.xex`** to the root of your drive (`Hdd1:\AnyLink360.xex`, or `Usb0:\AnyLink360.xex` if you have no internal hard drive). *(For Peer Pressure, copy it to `Hdd1:\PeerPressure\AnyLink360.xex` instead.)*
3. Extract **`AnyLink360_Manager_v5.1.zip`** to the root of the **same drive**.
4. Add AnyLink to a free plugin slot in **`launch.ini`** (after removing conflicting plugins):
   ```ini
   plugin1 = Hdd:\AnyLink360.xex
   ```
   - **ABadAvatar + XeUnshackle:** Always save `launch.ini` on your exploit USB drive (`Usb0:\launch.ini`).
   - **Peer Pressure:** Add `Plugin1 = Hdd:\PeerPressure\AnyLink360.xex` in **`pploader.ini`** instead (do not edit `launch.ini`).
5. **Restart your Xbox 360**, open **AnyLink 360 Manager**, and if you use a Bluetooth adapter go to **Settings → Firmware** to download the Bluetooth adapter files.

---

### Tested Setup & Support
Tested on **Xbox 360 Slim Corona (RGH)** and **Xbox 360 E Winchester (ABadAvatar + XeUnshackle)** with **Aurora** & **Omni360**, **TP-Link UB500 / UB500 Plus / UB600** Bluetooth adapters, and a **Realtek RTL8153** USB Ethernet adapter. Support future updates on Ko-fi starting at $1: **https://ko-fi.com/tupapa2712**

### Credits & Thanks
[AmpJack](https://github.com/Roasted-Codes/AmpJack) (`Roasted-Codes`) • [NetUsb360](https://github.com/marcusisdahl/NetUsb360) (`marcusisdahl`) • [CUsbEnet](https://github.com/proferabg/CUsbEnet) (`proferabg`) • [UsbdSecPatch](https://github.com/InvoxiPlayGames/UsbdSecPatch) (`InvoxiPlayGames`) • [XInputCapsPatch](https://github.com/dispew/XInputCapsPatch) (`dispew`) • [hiddriver360](https://github.com/EinTim23/hiddriver360) (`EinTim23`) • [xone](https://github.com/dlundqvist/xone) (`dlundqvist`) • [XboxTLS](https://github.com/JakobRangel/XboxTLS) (`JakobRangel`) • [BearSSL](https://www.bearssl.org/) • [t240.xex](https://github.com/Tupapa2712/xbox360-240p-plugin) (`Tupapa2712`) • [Peer Pressure](https://github.com/grimdoomer/Xbox360PeerPressure) (`grimdoomer`) • [pploader](https://github.com/proferabg/pploader) (`proferabg`) • [Blue360](https://github.com/sebastian09781/Blue360) (`sebastian09781`) • [bt360](https://github.com/TommyNps/bt360-main_clone_fix-1.0) (`TommyNps`) • `linux-firmware`
