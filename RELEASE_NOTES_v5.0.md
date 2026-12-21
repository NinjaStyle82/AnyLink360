# AnyLink 360 v5.0.0

<img width="2720" height="1530" alt="AnyLink 360" src="https://github.com/user-attachments/assets/0f303d99-6baa-4a81-a53d-0f3ac74b238a" />

**Use almost any controller, headset, keyboard, mouse, or USB Ethernet adapter on your Xbox 360 — now easier to set up and more reliable than ever.** Works on **RGH / JTAG / RGH3**, **ABadAvatar + XeUnshackle**, and **Peer Pressure + pploader (experimental)**.

### What You Need Before Starting

You only need a **USB Bluetooth adapter** if you want to connect wireless Bluetooth controllers, headphones, or speakers (wired USB controllers, 2.4 GHz dongles, USB audio, keyboards, and mice work **without** Bluetooth). If you want much faster wired internet — **almost 4x faster** than the built-in Xbox 360 Ethernet port — you can also plug in an optional **USB Ethernet adapter**! Just remove conflicting old plugins (`UsbdSecPatch`, `hiddriver`, `BT360`, `xw`, `xa`) while keeping your other plugins (like Stealth or `xbdm`).

### What's New & Improved in v5.0.0

- **Original Xbox (Xbox Classic) games:** Play Original Xbox games with your controllers and vibration.
- **USB Ethernet support (almost 4x faster internet):** Optional wired internet using a compatible USB Ethernet adapter (powered by **NetUsb360** / **CUsbEnet**). Enable **`USB ETHERNET (17559)`** in Manager Settings and restart. *Tip: plug the USB Ethernet adapter in at least once while the Xbox 360 is already turned on — after that, it will be detected automatically every time you restart!*
- **Automatic cold-boot Bluetooth & big stability boost:** Supported Bluetooth adapters now turn on automatically from a cold boot (with 60 adapter driver files included), the **Xbox Guide Quick Panel** now opens cleanly without leaving your game, **Guitar Mode** is built into Remap, and overall controller/audio stability is greatly improved.

### Controller Compatibility

| Controller / Device | Wired (USB) | Bluetooth *(needs BT adapter)* | 2.4 GHz Dongle |
|---|:---:|:---:|:---:|
| **PS3 / PS4 / PS5 DualSense & Edge** | ✅ | ✅ | — |
| **Xbox One / Xbox Series X\|S** | ✅ *(+ 3.5 mm headset)* | ✅ | ✅ *(Xbox Wireless Adapter)* |
| **Nintendo Switch Pro** | ✅ | ✅ | — |
| **8BitDo / GameSir / Flydigi** | ✅ | ✅ | ✅ |
| **Razer / iPega / GuliKit / Generic Pads** | ✅ | ✅ | ✅ *(selected models)* |
| **Original Xbox Pads / Fightsticks / Guitars** | ✅ | — | ✅ *(guitars)* |
| **USB Keyboards & Mice / Headsets & Audio** | ✅ | ✅ *(BT audio)* | ✅ |

### 3 Easy Ways to Install or Update

1. **Windows Installer (Easiest — Best for beginners):** Download **`AnyLink360_Installer.exe`** below, open it on Windows (nothing extra to install), pick your console type, connect over **FTP** or a **PC drive**, and click **Install**. It updates cleanly while keeping your settings, includes all 60 Bluetooth files offline (or downloads the latest from GitHub), removes conflicting plugins, and saves `launch.ini` in the right place automatically (including `Usb0:\launch.ini` for ABadAvatar). Restart your Xbox when done.
2. **Built-in Manager Updater (Directly on your Xbox 360):** Already have **v4.1 or newer** and internet on your Xbox? Open **AnyLink 360 Manager → Settings → `ACTUALIZAR (GITHUB)`**, press **A**, and restart when finished. *(Updating from v4.1? After restarting, open the new v5.0 Manager and press **A** on **Settings → `FIRMWARE (GITHUB)`** to get the 60-file Bluetooth pack, then restart once more.)*
3. **Manual Install (Copy files yourself):** Download the plugin for your console (`AnyLink360_RGH.xex` for RGH/JTAG/RGH3, or `AnyLink360_XeUnshackle.xex` for ABadAvatar), **rename it to `AnyLink360.xex`**, copy it to `Hdd1:\AnyLink360.xex` (or `Usb0:\AnyLink360.xex` if no HDD), extract **`AnyLink360_Manager_v5.0.zip`** to the same drive root, add `AnyLink360.xex` to any free slot in `launch.ini` (`Usb0:\launch.ini` on ABadAvatar), and restart. *(For **Peer Pressure**, rename `AnyLink360_PeerPressure.xex` to `AnyLink360.xex` inside `Hdd:\PeerPressure\` and edit `pploader.ini` only.)*

Full step-by-step guide & help: **[README.md](https://github.com/Tupapa2712/AnyLink360#readme)** · **[Report an Issue](https://github.com/Tupapa2712/AnyLink360/issues)**

### Tested Setup

Personally tested on **Xbox 360 Slim Corona (RGH)** and **Xbox 360 E Winchester (ABadAvatar + XeUnshackle)**, using a **TP-Link UB500 / UB600** Bluetooth adapter (Realtek RTL8761BU) and a **Realtek RTL8153** USB Ethernet adapter. You are welcome to test it on any Xbox 360 model, adapter, or controller you own!

### Credits & Support

- **Credits:** **[AmpJack](https://github.com/Roasted-Codes/AmpJack)** (`Roasted-Codes`), **[NetUsb360](https://github.com/marcusisdahl/NetUsb360)** (`marcusisdahl`), **[CUsbEnet](https://github.com/proferabg/CUsbEnet)** (`proferabg`), **[UsbdSecPatch](https://github.com/InvoxiPlayGames/UsbdSecPatch)** (`InvoxiPlayGames`), **[XInputCapsPatch](https://github.com/dispew/XInputCapsPatch)** (`dispew`), **[hiddriver360](https://github.com/EinTim23/hiddriver360)** (`EinTim23`), **[XboxTLS](https://github.com/JakobRangel/XboxTLS)** (`JakobRangel`), **[BearSSL](https://www.bearssl.org/)**, **[linux-firmware](https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git)**, **[t240.xex / 240p Dream](https://github.com/Tupapa2712/xbox360-240p-plugin)** (`Tupapa2712`), **[Peer Pressure](https://github.com/grimdoomer/Xbox360PeerPressure)** (`grimdoomer`), and **[pploader](https://github.com/proferabg/pploader)** (`proferabg`).
- **Special Thanks:** **[Blue360](https://github.com/sebastian09781/Blue360)** (`sebastian09781`), **[bt360](https://github.com/TommyNps/bt360-main_clone_fix-1.0)** (`TommyNps`), and everyone on Reddit & GitHub who tested and sent logs!
- **Support future updates (starting at $1):** ☕ **https://ko-fi.com/tupapa2712**

*Tested on real Xbox 360 consoles, but use at your own risk (especially the experimental Peer Pressure build). I am not responsible for bricked consoles or data loss.*
