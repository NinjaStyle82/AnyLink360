# AnyLink 360
<img width="2720" height="1530" alt="Anylink" src="https://github.com/user-attachments/assets/0f303d99-6baa-4a81-a53d-0f3ac74b238a" />

**Use almost any controller, headset, or keyboard & mouse on your Xbox 360 — wired or wireless.**

AnyLink 360 lets you play with PlayStation, Xbox One/Series, Switch, GameSir, 8BitDo, and generic controllers — plus Bluetooth or USB headphones, Xbox controller headphone jacks, and USB keyboards & mice — on a modded Xbox 360 (**RGH / JTAG** or **ABadAvatar + XeUnshackle**). Everything works in the dashboard, Aurora, and inside all games.

> **Bluetooth is 100% OPTIONAL.**
> You do **NOT** need a Bluetooth adapter if you don't plan to use Bluetooth. Wired USB controllers, 2.4 GHz USB controller dongles, Xbox 3.5 mm controller headsets, USB audio headsets/DACs, and USB keyboards & mice all work with **no Bluetooth adapter**. Only plug in a USB Bluetooth adapter if you want Bluetooth controllers or Bluetooth headphones.

> **IMPORTANT — All-in-One Plugin (Disable or Remove Old Plugins):**
> **AnyLink 360 is an all-in-one solution** that already includes and replaces every plugin previously used for controllers, audio, or peripherals — including **`UsbdSecPatch`**, **`HIDDriver`**, and **any other plugin for Bluetooth, USB audio, controllers, keyboards, or mice** (`xw.xex`, `xa.xex`, `BT360.xex`, etc.).
> It is **strongly recommended (practically mandatory)** to **disable or remove those older plugins in DashLaunch** so everything works properly. **Functionality and stability are NOT guaranteed** if you mix external plugins with AnyLink 360. *(The automatic Windows installer cleans them up for you automatically.)*

---

## Automatic Installer (Recommended)

Use **`AnyLink360_Installer.exe`** from the [latest Release](https://github.com/Tupapa2712/AnyLink360/releases/latest) — everything is packed inside one Windows app (both plugins, Manager, cover art, sound presets, and 36 Bluetooth firmwares):

1. Connect your Xbox 360 internal hard drive (`Hdd1:`) to your PC, **or** turn on your console and use **FTP**.
2. Run **`AnyLink360_Installer.exe`**.
3. Pick your console type (**RGH / JTAG** or **ABadAvatar + XeUnshackle**).
4. Follow the wizard. It automatically **deletes old AnyLink / BT360 files and settings**, removes conflicting plugins, copies everything safely to `Hdd1:`, and sets up `launch.ini`.
5. **Reboot your console** and open **AnyLink 360 Manager** from your dashboard.

> **Important Storage Warning:** Always install and test everything on the console's **internal hard drive (`Hdd1:`)**. Running the plugin from a USB flash drive or external hard drive is **at your own risk** and can cause console crashes or freezes (especially on ABadAvatar / XeUnshackle USB setups).

### Where Each File Goes (Don't Mix These Up!)

| Console Type | Where `AnyLink360.xex` & Manager go | Where `launch.ini` (DashLaunch) must be saved |
|---|---|---|
| **RGH / JTAG** | Internal Hard Drive (**`Hdd1:`**) | Internal Hard Drive (**`Hdd1:\launch.ini`**) |
| **ABadAvatar + XeUnshackle** | Internal Hard Drive (**`Hdd1:`**) | Exploit USB Drive (**`Usb0:\launch.ini`**) — pointing to `Hdd:\AnyLink360.xex` |

> **Critical for ABadAvatar + XeUnshackle users:**
> Your console boots the exploit from USB, so **DashLaunch reads `Usb0:\launch.ini`** and ignores `Hdd1:\launch.ini`:
> - **Keep the plugin and Manager on `Hdd1:`** (do not run the plugin from USB). *(When using `AnyLink360_Installer.exe` over **FTP**, it automatically writes `launch.ini` to `Usb0:\launch.ini` while keeping the files on `Hdd1:`.)*
> - **Always save `launch.ini` on `Usb0:`** with `plugin1 = Hdd:\AnyLink360.xex` (in DashLaunch: press **RB**, select **`Usb0:`**, and press **X** to save).
> - If the Manager says **"Plugin on disk - reboot console"**, double-check **`Usb0:\launch.ini`** and try putting `AnyLink360.xex` in **`plugin1`** without extra plugins (`AutoDNS`, `Xbdm`, `JRPC2`) to rule out a plugin conflict.

---

## Manual Install (Only If Not Using the Installer)

1. **Clean Install Required:** Before copying v3.0, **completely delete every file from previous versions** (any old `AnyLink360.xex`, `BT360.xex`, old `Apps\AnyLink 360*` folders, and old plugin lines in `launch.ini`).
2. Download the right plugin for your console from the [Releases page](https://github.com/Tupapa2712/AnyLink360/releases/latest):
   - **RGH / JTAG:** `AnyLink360_RGH.xex`
   - **ABadAvatar + XeUnshackle:** `AnyLink360_XeUnshackle.xex`
3. Rename the file to **`AnyLink360.xex`** and copy it to the root of **`Hdd1:`**.
4. Download **`AnyLink360_Manager_v3.0.zip`** and extract the **`Apps`** folder to the root of **`Hdd1:`**. *(Cover art is included right inside the Manager folder and works automatically in Aurora, Freestyle Dash, NXE, Series360, and XeXMenu.)*
5. Open **DashLaunch**, set `Hdd:\AnyLink360.xex` in **`plugin1`** (recommended, or another free slot), save **`launch.ini`** to **`Hdd:`** on **RGH / JTAG** or to your exploit USB drive **`Usb0:`** on **ABadAvatar + XeUnshackle** (press **RB** → select **`Usb0:`** → press **X**), and **reboot**.

> **Do NOT mix plugins:** Remember to disable or remove `UsbdSecPatch.xex`, `hiddriver.xex`, `xw.xex`, `xa.xex`, `BT360.xex`, and any other Bluetooth, USB audio, controller, keyboard, or mouse plugins in DashLaunch. Mixing plugins is unsupported and can break stability.

---

## Compatibility Table

### Consoles

| Console / Setup | Status | Notes |
|---|---|---|
| **RGH / JTAG** | Supported | Works at cold boot (use `AnyLink360_RGH.xex`). |
| **ABadAvatar + XeUnshackle** | Supported | Use `AnyLink360_XeUnshackle.xex` on `Hdd1:`. Wait for the console to finish booting before plugging in USB Bluetooth dongles if cold-boot isn't detected on your board. |
| **4GB Corona / Slim E (`IntMu:`)** | Supported | Supported natively. |

> **Console Testing Note:** I personally tested these builds on my own consoles (**Xbox 360 Slim Corona RGH** and **Xbox 360 E Winchester with ABadAvatar + XeUnshackle**), but you are welcome to test them on whatever Xbox 360 model or motherboard revision you have. If something behaves differently on your console, please open a GitHub issue with your log!

### Controllers & Accessories

| Device / Brand | Wired (USB / 2.4 GHz Dongle) | Bluetooth | Notes |
|---|---|---|---|
| **PS3 DualShock 3** | ✅ Supported | ✅ Supported | Full rumble, auto-reconnect, works as Player 1. |
| **PS4 DualShock 4 (incl. `054C:05C5`)** | ✅ Supported | ✅ Supported | Wired & BT rumble fixed; lightbar + experimental 3.5 mm jack audio. |
| **PS5 DualSense / Edge** | ✅ Supported | ✅ Supported | Wired & BT rumble fixed (all firmware versions); experimental 3.5 mm jack audio. |
| **Xbox One / Series X\|S** | ✅ Supported | ✅ Supported (BLE) | Wired 3.5 mm headset + mic + MixAmp HUD; BLE supported. |
| **Xbox Wireless Adapter for Windows (`02FE`/`02E6`)** | ✅ Supported | — | Tick the optional firmware download checkbox in `AnyLink360_Installer.exe` (downloads directly from Microsoft to `Hdd1:\Apps\AnyLink 360\firmware\`). Manual users can use `get-firmware-xbox-wireless.ps1` from the repo. |
| **Original Xbox Controllers** | ✅ Supported | — | Native XID support + rumble. |
| **Nintendo Switch Pro** | ⚠️ Experimental | ⚠️ Experimental | Basic compatibility; some models may still need button remapping. |
| **GameSir (Cyclone 1/2, Super Nova Pro, Nova Lite, G4 Pro)** | ✅ Supported | ✅ Supported | USB, 2.4 GHz dongles, and DS4 Bluetooth mode supported. |
| **8BitDo (Ultimate 2, Pro 2, etc.)** | ✅ Supported | ✅ Supported | 2.4 GHz receivers, XInput, DInput, and Bluetooth. |
| **Flydigi / GuliKit Hyperlink 2 / iPega PG-9218 / ShanWan** | ✅ Supported | ✅ Supported | 2.4 GHz dongles and Bluetooth supported. |
| **Hitbox / Fightsticks (GP2040-CE, Brook, ZeroPlus)** | ✅ Supported | — | Safe DirectInput support (no startup crash/reboot). |
| **PS3 Guitar Hero / Rock Band** | ✅ Supported | — | Guitars & drums supported. |
| **Generic XInput / DirectInput Pads** | ✅ Supported | ✅ Supported | Guided button remapping + 2D controller tester in Manager. |
| **USB Keyboard & Mouse** | ✅ Supported | — | Works in Aurora, Xbox Guide, DashLaunch, and all games (any brand). |

### Audio & Bluetooth Adapters

| Device | Support | Notes |
|---|---|---|
| **Bluetooth Adapters (BT 4.0 to 5.x)** | ✅ Supported | Automatic firmware loading for **Realtek RTL8761B/BUV** (**TP-Link UB500, TP-Link UB600, ASUS USB-BT500**), **Broadcom**, **CSR**, and **Barrot** (incl. **UGREEN CM748 BT 5.4 / BR8554 `33FA:0010`**) dongles, plus a built-in PC Firmware Tool in `AnyLink360_Installer.exe` (extracts from your PC or downloads online for any VID:PID). Simultaneous device limit (e.g. 2 devices at once) depends on your adapter hardware. |
| **Bluetooth Headphones & Speakers** | ✅ Supported | Game & console audio over A2DP, auto-reconnect, forget/disconnect in Manager. |
| **USB Audio Headsets / DACs / 2.4 GHz Dongles** | ✅ Supported | Plug-and-play UAC 1.0/2.0 audio + mic (incl. **Apple USB-C to 3.5 mm** and **2.4 GHz dual-channel Game/Chat USB dongles** like **Plantronics/Nacon RIG 800 HX** in PC mode) with automatic unmute. |
| **Xbox Controller 3.5 mm Headset & Mic (AmpJack)** | ✅ Supported | Game/Chat balance, 5-band EQ, 5.1 virtual surround, sidetone, noise gate, mic test, on-screen HUD (`Share` + D-Pad/bumpers), and LAN Team Voice. |

---

## What's New & Fixed in v3.0

I went through **every bug and request reported on Reddit and GitHub** for earlier versions and rebuilt v3.0 to fix them:

- **One-click Automatic Windows Installer (`AnyLink360_Installer.exe`):** Automatically deletes old files/configs, clears conflicting plugins, installs everything to `Hdd1:`, writes `launch.ini`, and includes a built-in **Bluetooth Dongle Firmware Tool** (plug a dongle into your PC to extract its firmware directly from Windows or download Realtek/Broadcom firmware online if your adapter isn't working out of the box).
- **Huge Bluetooth adapter upgrade:** Added Realtek & Broadcom automatic firmware loading — fixes **TP-Link UB500**, **UB600**, **ASUS USB-BT500**, and other adapters that connected before without finding any devices — plus **UGREEN CM748 BT 5.4 (Barrot BR8554 `33FA:0010`)** and PC firmware extraction/downloading.
- **USB & 2.4 GHz wireless headset audio fixes:** Improved UAC 1.0 audio support for **2.4 GHz Game/Chat dual-channel wireless headsets** (such as **Plantronics/Nacon RIG 800 HX** in `PC` mode) by properly prioritizing the Game channel and unmuting all Feature Units.
- **Xbox One / Series headset audio & MixAmp HUD (AmpJack):** Plug a normal 3.5 mm headset into your Xbox One/Series controller for game audio, mic chat, 5-band EQ, 5.1 virtual surround, and an on-screen HUD, plus support for the **Xbox Wireless Adapter for Windows**.
- **2.4 GHz dongles & more controllers:** Added **GameSir Cyclone 1/2**, **Super Nova Pro**, **GuliKit Hyperlink 2**, **iPega PG-9218**, **8BitDo 2.4G**, **Flydigi**, **Hitbox / GP2040-CE**, **PS3 Guitar Hero / Rock Band**, and **Original Xbox** controllers.
- **Wired rumble fixed on PS4 & PS5:** Fixed PS4 controllers (including `0x054C:0x05C5`) and DualSense / DualSense Edge controllers (including modern firmware) so vibration works over USB as well as Bluetooth.
- **USB Keyboard & Mouse fixed everywhere:** Now work inside **Aurora** and **all games**, not just the Xbox Guide or DashLaunch.
- **Manager & Cover Art fixed:** Fixed settings not saving when the plugin file is renamed, and added universal cover art (`nxeart` + fixed Aurora `.asset` files) right inside the Manager folder so artwork displays crisply on **any dashboard**.
- **Defaults to English & speaks 7 languages:** Plugin, on-screen alerts, and Manager all start in **English** by default (switchable anytime in Manager to Spanish, Portuguese, French, Russian, Polish, or German).
- **Major stability fixes:** Fixed E71 errors, red lights, Wi-Fi lockouts, USB storage lockouts, boot/plug-in freezes, ABadAvatar + XeUnshackle 1–2 minute freezes, 4GB `IntMu:` saves, and Xbox Series USB-C Guide button drops.

---

## Need Help, Found a Bug, or Want a Feature?

- **Want a new controller, dongle, or feature?** Open an issue on [GitHub Issues](https://github.com/Tupapa2712/AnyLink360/issues) — I actively check requests and test feedback!
- **Something not working?** Attach your log file to a GitHub Issue so I can see what happened right away.

### How to find and upload your log file
1. On your console, AnyLink 360 saves the plugin log at **`Hdd1:\Apps\AnyLink 360\AnyLink360.log`** (or `Hdd1:\AnyLink360.log` fallback) and the Manager log at **`Hdd1:\Apps\AnyLink 360\manager.log`** (or inside the Manager folder).
2. Connect to your Xbox over **FTP** (or plug the internal HDD into your PC) and copy **`AnyLink360.log`** (and `manager.log` if it's a Manager issue).
3. Open a new [GitHub Issue](https://github.com/Tupapa2712/AnyLink360/issues/new), describe your console type and controller/adapter, and **drag & drop `AnyLink360.log`** into the message box.

---

Want to support development? Every bit helps — you can donate on Ko-fi starting at $1.
https://ko-fi.com/tupapa2712

## Credits

*(Projects whose code or files are directly included in AnyLink 360)*

- **[AmpJack](https://github.com/Roasted-Codes/AmpJack) (`Roasted-Codes`)** — Wired Xbox One/Series GIP & Xbox Wireless Adapter (MT76) driver, 3.5 mm headset audio/mic, MixAmp DSP, 5-band EQ, 5.1 virtual surround, on-screen HUD, and LAN Team Voice (`AMPJACK_NOTICE.txt`).
- **[UsbdSecPatch](https://github.com/InvoxiPlayGames/UsbdSecPatch) (`InvoxiPlayGames`)** — USB controller security bypass for RGH/JTAG consoles.
- **[XInputCapsPatch](https://github.com/dispew/XInputCapsPatch) (`dispew`)** — Full controller capability reporting.
- **[hiddriver360](https://github.com/EinTim23/hiddriver360) (`EinTim23`)** — Kernel USB HID & USBD driver architecture reference.
- **[linux-firmware](https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git)** — Official Realtek & Broadcom Bluetooth USB firmware patches.

## Thanks

*(People whose research and community work helped me understand Xbox 360 hardware — without using code from their forks)*

- **[sebastian09781 — Blue360](https://github.com/sebastian09781/Blue360)**
- **[TommyNps — bt360-main_clone_fix](https://github.com/TommyNps/bt360-main_clone_fix-1.0)**
- The Xbox 360 homebrew community on GitHub and Reddit for all the testing, logs, and feedback.

---

## Support the Project

If AnyLink 360 helped you play on your Xbox 360 and you'd like to support bringing similar projects to **PS3, Wii U, and Original Xbox**, you can buy me a coffee here:

☕ **https://ko-fi.com/tupapa2712**

### Disclaimer

AnyLink 360 v3.0 has been tested on real Xbox 360 hardware (Slim Corona RGH and E Winchester ABadAvatar + XeUnshackle). However, every console setup is different — please install and use this software **at your own risk**. As the developer, I am not responsible for any bricked, corrupted, or damaged consoles.

*Sorry for the number of updates released over the past few days — optimizing this project to run reliably across as many Xbox 360 consoles, controllers, and adapters as possible takes a lot of hard work. Thank you all for your patience and support!*
