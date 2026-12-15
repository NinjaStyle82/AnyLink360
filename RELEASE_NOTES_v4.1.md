# AnyLink 360 v4.1

**Use almost any controller, headset, or keyboard and mouse on your Xbox 360 — wired or wireless.**

Supports **RGH / JTAG / RGH3**, **ABadAvatar + XeUnshackle**, and **Peer Pressure + pploader (EXPERIMENTAL)**.

> **Bluetooth is optional.** You only need a USB Bluetooth adapter for Bluetooth controllers, headsets or speakers. It is normal for Bluetooth to show as off when no adapter is connected.

> **PEER PRESSURE + PPLOADER IS EXPERIMENTAL - USE AT YOUR OWN RISK.** Peer Pressure modifies the console NAND image and HDD security sectors, does not officially support DashLaunch plugins, and can require a hardware NAND flasher if something goes wrong. Loading AnyLink through pploader can cause instability or prevent the console from booting. **I am not responsible for bricked consoles, NAND damage, or data loss.** See the [Peer Pressure section](#peer-pressure--pploader-experimental) below before installing.

## What's new in v4.1

- **Bluetooth cold-boot and BLE stability**
  - CSR 4.0 / clone dongles now recover when the USB reset does not re-enumerate them: AnyLink closes the old node and retries.
  - TP-Link **UB500 / UB500 Plus / UB600** use BLE Extended Scan, avoiding the RTL8761BU legacy-scan timeout.
  - BLE is enabled by default, and advertising/scan-response data is merged so a name that arrives in a separate packet is not lost.
- **8BitDo Pro 3 and Bluetooth reconnect (issue #42)**
  - `config.ini` and Link Keys are now read through the Xbox NT filesystem even when the drive letter is not mounted yet.
  - Controllers that paired successfully now keep their Link Key and reconnect after a reboot.
- **Flydigi Vader 4 Pro (issue #38) and Direwolf (issue #40)**
  - DInput / 2.4 GHz receiver: AnyLink claims the vendor HID interface 2, decodes the Flydigi report and adds Home/Guide.
  - Bluetooth: BLE report-map decoding, Flydigi fallback and Home from byte 12.
  - Switch mode: full Switch Pro USB handshake with retry until the controller reports the 0x30 full-mode report.
  - If a Flydigi unit only exposes native XInput (no vendor HID interface), use **DInput mode** on Xbox 360.
- **OG Xbox / original Xbox games**
  - Fixed the OG Xbox input path for `0xFFFE07D2`: virtual pads now register with contexts `0x10000005..0x10000008` and UID base `0xA7553952` (the same registration used by hiddriver360 and recognized by XeFu). `XamInputGetState` is bypassed for that title and the kernel `XInputdReadState` hook serves the pad. The log prints `[XV] Modo Xbox clasico activado` and the first `[XV] OG XInputdReadState ctx=...` line.
- **t240.xex / 240p Dream 3.1**
  - AnyLink keeps its base at `0x91D00000`, separate from `t240.xex` and `hidmouse.xex`.
  - When `t240.xex` is loaded, AnyLink skips its HUD/VdSwap hook.
  - When `hidmouse.xex` is loaded, AnyLink leaves mouse and keyboard capture to the native HID path.
  - Project: [t240.xex / 240p Dream](https://github.com/Tupapa2712/xbox360-240p-plugin).
- **Razer Wolverine V2 on kernel 17349 (issue #34)**
  - The AmpJack GIP bridge now uses a direct USBD mode on kernels without the 17559 Usbd DPC address.
  - Reconnect the controller after the dashboard starts for the first test.
- **Kernel 17511**
  - Added to the supported build list.
- **No internal HDD / USB-only install**
  - Community test on an **Xbox 360 Slim with no hard disk**: plugin, Manager and `launch.ini` on **`Usb0:`**, CSR 4.0 dongle, Bluetooth ready, aftermarket PS4 controller working.
- **Peer Pressure + pploader**
  - **Experimental.** The Windows installer now has a separate Peer Pressure option and the Manager supports a third plugin variant.
  - The PP plugin is based on the RGH build and is installed to `Hdd:\PeerPressure\AnyLink360.xex`; the installer edits `pploader.ini` instead of `launch.ini`.
  - The installer now updates all accessible `pploader.ini` files (USB/HDD/other mounted drives), creates an HDD fallback, writes without a UTF-8 BOM, and only touches `Plugin1..Plugin5` inside `[Plugins]`. This avoids the silent "plugin not loaded" case when a USB `pploader.ini` takes priority over the HDD one.
  - The Manager detects the PP variant and can update it from GitHub Releases using the `pp`/`sha256_pp` manifest entries.
  - Peer Pressure does not officially support DashLaunch plugins, and this variant can cause instability or boot problems. The author accepts no liability for bricked consoles, NAND damage, or data loss.
- **Other fixes**
  - Better Bluetooth recovery, storage-path handling, and small installer/Manager fixes.
  - **Fixed the false `PLUGIN ON DISK - REBOOT CONSOLE` error** caused by a newer plugin being installed with an old Manager left in a local `Apps` folder. The installer now checks the latest GitHub Release for the selected plugin and Manager XEX, verifies SHA256, and falls back to its embedded payload; it no longer depends on loose local plugin/Manager files. The IPC protocol was kept backward-compatible (3.1.4) so v4.0 and v4.1 Manager/plugin can still attach to each other.
  - **Cold-boot Bluetooth detection** no longer depends on a manual hot-plug. The cold probe now performs the official USBD reset/re-enumeration first and uses direct attach only as a fallback; BLE is activated only after HCI reset and firmware upload. This is a general fix for any Bluetooth adapter, Xbox model and hack.
  - **Manager self-update from GitHub Releases.** Settings > ACTUALIZAR (GITHUB) checks a plain `update.txt` manifest, downloads the variant reported by the plugin, verifies SHA256, keeps a `.bak`, and stages the Manager relaunch. HTTPS uses XboxTLS/BearSSL with current GitHub trust anchors, not the old XHttp store.
  - **Manager FIRMWARE screen.** Settings > FIRMWARE (GITHUB) reads a separate `firmware.txt`, downloads `AnyLink360_firmware.pack`, verifies SHA256 and structure, and extracts redistributable Realtek/Broadcom firmware to `Apps\AnyLink 360\firmware`. `update.txt` is not modified. Reboot after updating. The Xbox Wireless Adapter (`02FE`/`02E6`) remains exclusive to the PC installer's Bluetooth Dongle Firmware Tool and its Windows Driver Store/CAB handling.
  - **Windows installer auto-download.** The installer now obtains the latest plugin variant and Manager XEX from the latest GitHub Release (SHA256-verified) when available, with the embedded payload as a fully offline fallback. The Bluetooth firmware tool, `BtFirmwareDialog`, Driver Store extraction, internet download and Xbox Wireless Adapter CAB handling are unchanged.

## Confirmed by testers

- Xbox 360 Slim with **no internal HDD**, manual install on `Usb0:`.
- **CSR 4.0** Bluetooth dongle, Bluetooth ready, **aftermarket PS4 controller** working.
- **Peer Pressure** with **pploader** (community report).

The other new device fixes (Flydigi, 8BitDo Pro 3 reconnect, Razer 17349, OG Xbox, t240/240p Dream, UB500 Plus) are included in this build but still need confirmation on each user's hardware. Please send logs after testing.

## Why the firmware tool does not guarantee 100% compatibility

The installer includes firmware files and a Bluetooth firmware tool for supported chipsets, and the Manager has a FIRMWARE screen for the same redistributable base files. It is not a universal compatibility guarantee:

- Firmware only helps radios whose chipset and firmware revision are in the database.
- It cannot add a controller protocol. Flydigi, Direwolf, Switch, PS4 and Xbox controllers need protocol support in AnyLink.
- AIC8800D80 and other combo Bluetooth + Wi-Fi adapters use a different architecture and are not covered by the RTL8761BU files.
- 2.4 GHz controller dongles do not use Bluetooth firmware; they need a USB HID profile.
- CSR 4.0 clones use ROM firmware and cannot be reflashed by the tool.
- The controller must be in the correct mode (DInput / XInput / Switch / 2.4 GHz / BLE) and in pairing mode.
- Other plugins and cold-boot USB timing can still affect detection.

No installer can guarantee 100% compatibility with every controller and every dongle. v4.1 fixes the reported models and adds diagnostics. See `COMPATIBILITY.md` for the detailed list.

## How to install

1. Download **`AnyLink360_Installer.exe`** from this release.
2. Run it on Windows.
3. Connect to your Xbox by **FTP** (default) or plug the Xbox hard drive into your PC.
4. Choose **RGH / JTAG / RGH3**, **ABadAvatar + XeUnshackle**, or **Peer Pressure + pploader (EXPERIMENTAL)**.
5. Follow the steps. The installer tries the latest GitHub Release for the selected plugin and Manager XEX, verifies SHA256, and falls back to its embedded payload if the release is unavailable. Then reboot the Xbox.
6. Open **AnyLink 360 Manager** from Aurora.

The Peer Pressure option requires Peer Pressure and pploader to be installed already. The installer does not install those components and does not modify the NAND.

### No internal HDD?

Use the manual install from the README:

- Copy `AnyLink360_RGH.xex` (or the XeUnshackle variant) to `Usb0:\AnyLink360.xex`.
- Extract `AnyLink360_Manager_v4.1.zip` to `Usb0:\`.
- Put `plugin1 = Usb0:\AnyLink360.xex` in `launch.ini` on the USB, remove other plugins and reboot.
- The Windows installer currently targets the internal HDD; for a USB-only console use the manual steps.

## Peer Pressure + pploader (EXPERIMENTAL)

**Read the warning at the top of these notes before using this variant.**

Peer Pressure is a persistent softmod that modifies the NAND image and HDD security sectors. Its official documentation warns that a failed install may require a hardware NAND flasher. Peer Pressure **does not officially support DashLaunch or DashLaunch plugins**. AnyLink is loaded through **pploader**, a third-party plugin loader, and this variant is experimental and not officially supported by Peer Pressure or pploader.

**Use at your own risk. I am not responsible for bricked consoles, NAND damage, or data loss. Do not install this variant on a console you cannot recover.**

Requirements and installation:

- Install Peer Pressure and run the PPLoader Installer first. This release does not install Peer Pressure or pploader and does not modify the NAND.
- Peer Pressure needs a compatible console and a mechanical HDD.
- The installer copies the PP plugin (based on the RGH build) to `Hdd:\PeerPressure\AnyLink360.xex`.
- pploader reads `Usb0:\pploader.ini` first, then `Hdd1:\pploader.ini`, and only uses `Plugin1..Plugin5` inside `[Plugins]`. The installer updates every accessible `pploader.ini` (HDD, USB root when mounted, and other mounted drives with the file) and creates an HDD fallback with AnyLink if needed. In drive mode it scans other mounted drives for `pploader.ini`; if the USB file is connected only to the console or is not mountable on Windows, use FTP mode. The installer writes the file without a UTF-8 BOM and preserves other entries.
- The installer adds `PluginN = Hdd:\PeerPressure\AnyLink360.xex` to the existing AnyLink slot or the first free `Plugin1..Plugin5` slot. It does **not** overwrite another plugin and stops if all five slots are full.
- **Do not use `launch.ini` for Peer Pressure.**
- pploader reads the plugin list only once at boot, after USB enumeration, and loads sysdll modules at that point. Reboot after editing `pploader.ini` or updating AnyLink.
- pploader cannot read a `pploader.ini` of 16 KB or more; the installer now checks the resulting size and reports the path instead of leaving an unreadable file.
- When the Manager has no active plugin and Peer Pressure is selected, its fallback now checks `pploader.ini` before `launch.ini`, avoiding updates to a stale DashLaunch path.
- Keep a USB stick with a clean `pploader.ini` and a recent Peer Pressure backup for recovery.
- Peer Pressure updates can require pploader to be reinstalled, which may remove the AnyLink entry. Reinstall AnyLink if needed after a Peer Pressure update.

### Manual update

Replace the old plugin and extract **`AnyLink360_Manager_v4.1.zip`** to `Hdd1:\` (or `Usb0:\`).

The v4.1 Manager can also update the plugin and itself from **Settings > ACTUALIZAR (GITHUB)**. That needs a release containing `update.txt` and `AnyLink360_Manager.xex`.

## FIRMWARE screen (Manager)

Open **Settings > FIRMWARE (GITHUB)** and press **A**. The Manager downloads `firmware.txt` and `AnyLink360_firmware.pack` from the same latest GitHub Release, checks the pack SHA256/size/structure, and extracts the firmware files to `Apps\AnyLink 360\firmware`. Reboot the console (or replug the dongle after boot) so the plugin loads them.

The pack contains only redistributable Realtek/Broadcom `.bin`/`.hcd` files already published by the project (Realtek from `linux-firmware`; Broadcom files already in the project). It intentionally excludes Xbox Wireless Adapter firmware (`02FE`/`02E6`) and anything extracted from the Windows Driver Store. Those stay exclusive to the PC installer's **Bluetooth Dongle Firmware Tool**, which is unchanged.

`firmware.txt` is a separate manifest; `update.txt` is not modified:

```text
manifest=1
version=1.0.0
pack=AnyLink360_firmware.pack
sha256_pack=<64 hex characters>
size_pack=<bytes>
files=<number of files>
```

The pack is a small little-endian `ALFWPACK` v1 container. The Manager writes the files on the same drive as the plugin/Manager (`Hdd1:` or `Usb0:`) under `Apps\AnyLink 360\firmware`; it does not delete extra/custom firmware files.

## Files in this release

- `AnyLink360_Installer.exe` — the easy installer for Windows.
- `AnyLink360_RGH.xex` — plugin for RGH / JTAG / RGH3.
- `AnyLink360_RGH_JTAG.xex` — same build as the RGH plugin (kept for compatibility).
- `AnyLink360_XeUnshackle.xex` — plugin for ABadAvatar + XeUnshackle.
- `AnyLink360_PeerPressure.xex` — plugin for **Peer Pressure + pploader (EXPERIMENTAL)**. Based on the RGH build; see the Peer Pressure warning.
- `AnyLink360_Manager_v4.1.zip` — the Manager, cover art and presets for manual installation.
- `AnyLink360_Manager.xex` — plain Manager XEX used by the in-console updater.
- `update.txt` — update manifest (version, exact asset names and SHA256 values).
- `firmware.txt` — separate firmware manifest (pack name, SHA256, size and file count).
- `AnyLink360_firmware.pack` — redistributable Bluetooth firmware pack used by the Manager's FIRMWARE screen.
- `README.md`, `README_INSTALL.txt` and `COMPATIBILITY.md` — install and compatibility notes.

## Manager self-update details

The Manager reads:

`https://github.com/Tupapa2712/AnyLink360/releases/latest/download/update.txt`

The manifest format is:

```text
manifest=1
version=4.1.0
rgh=AnyLink360_RGH.xex
xe=AnyLink360_XeUnshackle.xex
pp=AnyLink360_PeerPressure.xex
manager=AnyLink360_Manager.xex
sha256_rgh=<64 hex characters>
sha256_xe=<64 hex characters>
sha256_pp=<64 hex characters>
sha256_manager=<64 hex characters>
```

The active plugin reports its real release version, build variant (RGH/JTAG, XeUnshackle or the experimental Peer Pressure variant) and loaded XEX path through IPC exports. If the plugin is not active, the Manager reads `launch.ini`/`pploader.ini`, scans the usual locations and inspects the build marker; on the update screen, **X** cycles RGH, XE and PP. A wrong variant or missing file is never guessed silently.

The plugin XEX is backed up as `<file>.bak` and replaced in its active drive. The Manager XEX is downloaded to a staging file, verified, and launched; that staging copy replaces the installed `default.xex` (with a `.bak`) and relaunches. Any network, TLS, HTTP or SHA256 error stops the update before overwriting and is shown in the update screen.

For a release, upload `update.txt`, `firmware.txt`, `AnyLink360_firmware.pack`, all three plugin XEX files and `AnyLink360_Manager.xex` together. After building, `package_release.ps1` updates the Manager ZIP/installer payload, rebuilds the PC installer, and calls `make_update_assets.ps1` to create the manifests, plain Manager XEX, firmware pack and `dist\v<version>` staging folder. The PC installer and the Manager ZIP remain for initial installs.

## Important notes and known limitations

- **Plugin/Manager compatibility:** the IPC protocol remains 3.1.4, so a v4.0 Manager can attach to a v4.1 plugin and vice versa. The installer tries the latest GitHub Release first and falls back to its embedded payload; it does not depend on loose local plugin/Manager files. For a manual update, use the plugin and `AnyLink360_Manager_v4.1.zip` from the same release to get all fixes.
- **Firmware downloads:** the Manager FIRMWARE screen needs a release with `firmware.txt` and `AnyLink360_firmware.pack`. It downloads a complete redistributable pack (about 1.55 MB), verifies SHA256, and does not remove custom files. Reboot after updating. Xbox Wireless Adapter firmware and Windows Driver Store extraction remain exclusive to the PC installer's Bluetooth Dongle Firmware Tool.
- **Long-press RB to exit Aurora** to the stock dashboard and **long-press PS/Guide to power off** can be registered as a simple press when using a controller through AnyLink. Use the original Xbox 360 controller for those two system actions for now.
- Keep the plugin and Manager on the same storage root. USB0 works, but use the manual install and put AnyLink first in `launch.ini`.
- On **ABadAvatar + XeUnshackle**, `launch.ini` must be saved on the exploit USB drive (`Usb0:`).
- **Peer Pressure + pploader is experimental.** Peer Pressure does not officially support DashLaunch plugins, and pploader is a third-party loader. This variant can cause instability, crashes, input loss or boot failure. Peer Pressure updates can require pploader to be reinstalled. The author accepts no liability for bricked consoles, NAND damage or data loss.
- Remove or disable older controller, Bluetooth and USB audio plugins (`UsbdSecPatch`, `HIDDriver`, `BT360.xex`, `xw.xex`, `xa.xex`) and put AnyLink first. The installer does this for you.
- If a Bluetooth adapter is not found at startup, unplug it and plug it back in after the Xbox has started.
- If a controller is not detected while 240p is active, send `AnyLink360.log`, the t240 version and whether `hidmouse.xex` is loaded.

## Feedback

If something still does not work, open an issue here: https://github.com/Tupapa2712/AnyLink360/issues

Please add **`Hdd1:\Apps\AnyLink 360\AnyLink360.log`** (or `Usb0:\...`), and **`manager.log`** if the problem is in the Manager. For controller/dongle issues, include the exact model and `VID:PID` if known.

## Support

If AnyLink 360 helped you, you can support future updates on Ko-fi:

☕ **https://ko-fi.com/tupapa2712**

## Credits and thanks

- **[t240.xex / 240p Dream](https://github.com/Tupapa2712/xbox360-240p-plugin)**, **AmpJack** (`Roasted-Codes`), **UsbdSecPatch** (`InvoxiPlayGames`), **XInputCapsPatch** (`dispew`), **hiddriver360** (`EinTim23`), and **linux-firmware** for Bluetooth firmware.
- **Peer Pressure** (`grimdoomer`) and **pploader** for the softmod/plugin-loader path.
- **sebastian09781 (Blue360)**, **TommyNps (bt360-main_clone_fix)**, and everyone on Reddit and GitHub who tested builds and shared logs.

**Disclaimer:** Tested on real Xbox 360 consoles, but every setup is different. Use at your own risk. This includes the experimental Peer Pressure + pploader variant: Peer Pressure modifies NAND and HDD security sectors, does not officially support DashLaunch plugins, and loading AnyLink through pploader can prevent the console from booting. I am not responsible for bricked consoles, NAND damage, or data loss.
