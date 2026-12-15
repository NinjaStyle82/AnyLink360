# AnyLink 360 v4.1
<img width="2720" height="1530" alt="AnyLink 360" src="https://github.com/user-attachments/assets/0f303d99-6baa-4a81-a53d-0f3ac74b238a" />

**Play on your Xbox 360 with almost any controller.**

AnyLink 360 is a free add-on for modded Xbox 360 consoles (**RGH / JTAG / RGH3**, **ABadAvatar + XeUnshackle**, and **Peer Pressure + pploader (EXPERIMENTAL)**). It lets you use PS3, PS4, PS5, Xbox One/Series, original Xbox, Switch Pro, GameSir, 8BitDo, Flydigi and many other controllers — wired, with a wireless USB receiver, or over Bluetooth. You can also use Bluetooth and USB headsets, Xbox controller headsets, and USB keyboards and mice. It works in Aurora, the Xbox dashboard, and in games.

> **Bluetooth is optional.** You only need a USB Bluetooth adapter for Bluetooth controllers, headsets or speakers. It is normal for Bluetooth to show as off when no adapter is connected.

> **Only remove plugins that do the same job.** AnyLink 360 can live alongside unrelated plugins. For best results, remove or disable older controller, Bluetooth and USB audio plugins (`UsbdSecPatch`, `HIDDriver`, `BT360.xex`, `xw.xex`, `xa.xex`) and put AnyLink **first** in `launch.ini` (or before other controller/Bluetooth plugins in `pploader.ini` for Peer Pressure). The Windows installer adds it to a free slot for you.

> **IPC compatibility and installer downloads.** The IPC protocol remains at 3.1.4, so a v4.0 Manager can attach to the v4.1 plugin and vice versa. This prevents the false `PLUGIN ON DISK - REBOOT CONSOLE` message. The Windows installer automatically checks the latest GitHub Release for the selected plugin and the Manager XEX, verifies their SHA256, and uses the embedded payload as a fallback when GitHub is unavailable. It never needs loose plugin/Manager files next to the `.exe`. For a manual update, still use files from the same release to get all current fixes.

## Peer Pressure + pploader (EXPERIMENTAL)

> **Read this before installing the Peer Pressure variant.**
>
> **Peer Pressure itself modifies the Xbox 360 NAND image and HDD security sectors.** The official Peer Pressure documentation warns that a failure can require a hardware NAND flasher to recover. Peer Pressure **does not officially support DashLaunch or its plugins**.
>
> AnyLink is loaded on Peer Pressure through **pploader**, a third-party plugin loader. Our Peer Pressure variant is **experimental and not officially supported by Peer Pressure or pploader**. Loading kernel/XAM hooks through pploader can cause instability, crashes, input loss, or prevent the console from booting.
>
> **Use at your own risk. I am not responsible for bricked consoles, NAND damage, data loss, or any other damage caused by using this variant. Do not use it on a console you cannot recover.**
>
> Keep a USB stick with a **clean `pploader.ini`** and a recent Peer Pressure system backup available for recovery. If a bad plugin prevents boot, pploader can be recovered by booting with a USB stick whose root contains a clean `pploader.ini`.

Requirements and behavior:

- Install **Peer Pressure** and run the **PPLoader Installer** on the console first. This installer does **not** install Peer Pressure or pploader and does not modify the NAND.
- Peer Pressure requires a compatible console and a mechanical HDD. See the [Peer Pressure README](https://github.com/grimdoomer/Xbox360PeerPressure) for console/HDD compatibility.
- The installer places the plugin at `Hdd:\PeerPressure\AnyLink360.xex`, installs the Manager under `Apps\AnyLink 360 Manager`, and edits `pploader.ini`.
- pploader reads `Usb0:\pploader.ini` first, then `Hdd1:\pploader.ini`, and only uses `Plugin1..Plugin5` inside `[Plugins]`. The installer updates every accessible `pploader.ini` (HDD, USB root when mounted, and other mounted drives with the file) and creates an HDD fallback with AnyLink if needed, so removing the USB still leaves a working fallback. In PC drive mode it scans other mounted drives for `pploader.ini`; if the active USB file is connected only to the console or is not mountable on Windows, use FTP mode. The installer rewrites the file without a UTF-8 BOM (pploader's parser does not skip one), keeps other entries, and only uses the existing AnyLink slot or a free slot.
- pploader supports five plugin slots. The installer uses the existing AnyLink slot or the first free `PluginN` slot; it will not overwrite another plugin. If all five slots are full, it stops and tells you.
- **Do not add AnyLink to `launch.ini` for Peer Pressure.** Peer Pressure does not use DashLaunch.
- pploader only reads `pploader.ini` once at boot, after USB enumeration, and loads the listed sysdll modules then. After editing the file, updating AnyLink through the Manager, or reinstalling pploader, reboot the console.
- pploader rejects `pploader.ini` files of 16 KB or more. The installer checks the resulting file and stops with the path if the limit would be exceeded, instead of leaving a file pploader cannot read.
- When the Manager cannot find the active plugin and Peer Pressure is selected, it now searches `pploader.ini` before `launch.ini`, so a stale DashLaunch file cannot redirect the update to the wrong path.
- Peer Pressure updates can require pploader to be reinstalled, which may remove AnyLink registration. Reinstall AnyLink if necessary after a Peer Pressure update.
- This variant uses the same code as the RGH build (including UsbdSecPatch), with a separate build marker and installation layout.

## Install (recommended)

1. Download **`AnyLink360_Installer.exe`** from the [latest release](https://github.com/Tupapa2712/AnyLink360/releases/latest).
2. Run it on Windows.
3. Connect to your Xbox by **FTP** (default) or plug the Xbox hard drive into your PC.
4. Choose **RGH / JTAG / RGH3**, **ABadAvatar + XeUnshackle**, or **Peer Pressure + pploader (EXPERIMENTAL)**.
5. Follow the steps. The installer tries the latest GitHub Release first, then copies everything to the internal hard drive and updates `launch.ini` for RGH/XeUnshackle, or `pploader.ini` for Peer Pressure.
6. Reboot the Xbox and open **AnyLink 360 Manager**.

The installer also includes a Bluetooth firmware tool and can install the Xbox Wireless Adapter for Windows. The v4.1 Manager has its own **FIRMWARE** screen for downloading redistributable firmware packs from GitHub; see below.

> **Peer Pressure precondition:** the Peer Pressure option requires Peer Pressure and pploader to be installed already. Read the [Peer Pressure warning](#peer-pressure--pploader-experimental) above. The installer does not install Peer Pressure or pploader and is not responsible for bricked consoles or data loss.

### Manual install (internal HDD or USB only)

1. Download the right plugin for your console:
   - RGH / JTAG / RGH3: `AnyLink360_RGH.xex` (or `AnyLink360_RGH_JTAG.xex`; both are the same build).
   - ABadAvatar + XeUnshackle: `AnyLink360_XeUnshackle.xex`.
   - Peer Pressure + pploader (EXPERIMENTAL): `AnyLink360_PeerPressure.xex`.
2. Copy the plugin:
   - For RGH/JTAG and XeUnshackle, rename it to **`AnyLink360.xex`** and copy it to **`Hdd1:\AnyLink360.xex`** (or **`Usb0:\AnyLink360.xex`** on a USB-only setup).
   - For Peer Pressure, copy `AnyLink360_PeerPressure.xex` to **`Hdd:\PeerPressure\AnyLink360.xex`**.
3. Extract **`AnyLink360_Manager_v4.1.zip`** to the same root (`Hdd1:\` or `Usb0:\`) so that `Apps\AnyLink 360 Manager\` appears there.
4. Register the plugin with the loader used by your hack:
   - **RGH / JTAG / RGH3:** in DashLaunch, add AnyLink to a free plugin slot, for example `plugin1 = Hdd:\AnyLink360.xex` or `plugin1 = Usb0:\AnyLink360.xex`.
   - **Peer Pressure / pploader:** in `pploader.ini` (USB root takes priority, otherwise HDD root), add `PluginN = Hdd:\PeerPressure\AnyLink360.xex` in a free `Plugin1..Plugin5` slot. **Do not use `launch.ini` for Peer Pressure.**
   Remove conflicting controller/Bluetooth/USB-audio plugins and reboot.
   - On ABadAvatar, save `launch.ini` on the exploit USB (`Usb0:`).
5. Open **AnyLink 360 Manager** from Aurora. A green banner means the plugin is active.

> **No internal HDD:** a community test on an Xbox 360 Slim with no hard disk worked with everything installed manually on `Usb0:` (plugin, Manager and `launch.ini` on USB), using a CSR 4.0 dongle and an aftermarket PS4 controller. The Windows installer still targets the internal HDD; use the manual steps for a USB-only setup.

> **Peer Pressure and USB:** Peer Pressure requires its compatible mechanical HDD. `pploader.ini` can be on the USB root or HDD root; pploader checks USB first. The plugin itself can be on the HDD as described above. The installer updates every accessible `pploader.ini`, including mounted USB drives; if the USB is connected only to the console or is not mountable on Windows, use FTP mode.

## What's new in version 4.1

- **Bluetooth adapters:** fixed cold-boot recovery for CSR 4.0 clones. **TP-Link UB500 / UB500 Plus / UB600** now use BLE Extended Scan, avoiding the legacy-scan timeout of the RTL8761BU. BLE is enabled by default.
- **8BitDo Pro 3 / Bluetooth reconnect:** `config.ini` and Link Keys are now read through the NT filesystem even before the drive letter is mounted. Paired devices reconnect after a reboot instead of forgetting their keys (GitHub #42).
- **Flydigi Vader 4 Pro and Direwolf:** support for the DInput / 2.4 GHz vendor interface (including Home/Guide), BLE decoding, and a full Switch Pro handshake. For Flydigi units that only expose native XInput and no vendor HID interface, use **DInput mode**.
- **OG Xbox (original Xbox games):** the virtual pad is registered with the same XInput contexts used by hiddriver360 and XeFu (`0x10000005..0x10000008`, UID base `0xA7553952`), so Xbox Classic games can see it. The XAM `XamInputGetState` hook is bypassed for title `0xFFFE07D2` and the kernel `XInputdReadState` path serves the pad instead.
- **t240.xex / 240p Dream 3.1:** compatibility mode keeps AnyLink at its safe base address, skips the HUD hook when `t240.xex` is loaded, and leaves mouse/keyboard capture to `hidmouse.xex` when that plugin is loaded.
- **Razer Wolverine V2 on kernel 17349:** the GIP bridge now has a direct mode on kernels without the 17559 Usbd DPC address. Reconnect the controller after boot for the first test.
- **Kernel 17511** support moved into the standard build.
- **Installer downloads the latest release:** on install, the Windows installer checks the latest GitHub Release for the selected plugin and the Manager XEX, verifies their SHA256, and falls back to its embedded payload if GitHub is unavailable or the manifest is missing. It never depends on loose local plugin/Manager files. The IPC protocol stays backward-compatible, so an old local `Apps` folder can no longer produce the false **`PLUGIN ON DISK - REBOOT CONSOLE`** message.
- **Cold-boot Bluetooth detection:** the cold probe now tries the official USBD reset/re-enumeration first and uses the direct-attach path only as a fallback. BLE is armed only after HCI reset and firmware upload finish. This applies to every adapter, console model and hack instead of requiring a hot-plug.
- **More Bluetooth reliability:** scan responses are merged so controller names are not lost between packets, and Flydigi/Vader names are accepted for automatic BLE connection.
- **Manager self-update from GitHub Releases:** Settings → **ACTUALIZAR (GITHUB)** reads a small `update.txt` manifest, downloads the matching plugin variant and Manager XEX over HTTPS/TLS 1.2, verifies SHA256, keeps backups, and stages the Manager relaunch. No PC, no server, and no GitHub API/JSON are required. The plugin is replaced in its active drive (`Hdd1:` or `Usb0:`) and becomes active on the next console boot.
- **Manager FIRMWARE screen:** Settings → **FIRMWARE (GITHUB)** downloads a separate `firmware.txt` manifest and a redistributable Bluetooth firmware pack from the same GitHub Release, verifies the pack SHA256, and extracts the files to `Apps\AnyLink 360\firmware` for the next boot. `update.txt` is not modified. Only Realtek/Broadcom firmware already published by the project is included; Xbox Wireless Adapter firmware (`02FE`/`02E6`) remains exclusive to the PC installer's `BtFirmwareDialog`.
- **Peer Pressure + pploader (EXPERIMENTAL):** the Windows installer now has a separate Peer Pressure option, and the Manager now recognizes a third plugin variant for updates. The installer copies the RGH-based plugin to `Hdd:\PeerPressure\AnyLink360.xex` and edits all accessible `pploader.ini` files without a BOM, preserving their other entries; see the [experimental warning](#peer-pressure--pploader-experimental). Peer Pressure does not officially support DashLaunch plugins, and the author accepts no liability for bricked consoles, NAND damage, or data loss.
- Many small fixes for controllers, receivers, Bluetooth cold boot, storage paths and the Manager/installer.

See the [v4.1 release notes](RELEASE_NOTES_v4.1.md) for the full list, and [COMPATIBILITY.md](COMPATIBILITY.md) for the confirmed hardware and known limitations.

## Updating from the Manager (GitHub Releases)

The v4.1 Manager can update the plugin and itself without the PC installer.

1. Open **Settings > ACTUALIZAR (GITHUB)** and press **A**. The Manager downloads:
   `https://github.com/Tupapa2712/AnyLink360/releases/latest/download/update.txt`
2. It chooses **RGH/JTAG**, **XeUnshackle/ABadAvatar**, or **Peer Pressure/pploader (EXPERIMENTAL)** from the variant reported by the active plugin. If the plugin is not active, it reads `launch.ini`/`pploader.ini`, scans the usual install paths, and inspects the build marker inside the XEX. Press **X** on the update screen to cycle through RGH, XE and PP if the automatic detection is not enough.
3. It downloads the selected XEX, verifies its SHA256, creates `<file>.bak` and replaces the file in the active drive (`Hdd1:` or `Usb0:`). The plugin becomes active on the next console boot.
4. The Manager asset is downloaded to `AnyLink360_Manager_update.xex`, verified, and launched. That staging copy replaces `default.xex` (with a `.bak`) and relaunches the canonical Manager, so the running XEX is never overwritten while it is executing.
5. Any network, TLS, HTTP or SHA256 error aborts before overwriting, leaves the old files in place, and shows the error in **ACTUALIZAR**.

The HTTPS client is **XboxTLS + BearSSL** (TLS 1.2) with current GitHub trust anchors embedded in the Manager; it does not use the old XHttp certificate store. The source is under `third_party/XboxTLS`, and `manual_build_xboxtls.bat` rebuilds its static library.

For the Peer Pressure variant, the Manager downloads the PP asset to the path reported by the plugin or found in `pploader.ini` (normally `Hdd:\PeerPressure\AnyLink360.xex`). The Peer Pressure variant remains **experimental**; the updater does not change that risk.

### `update.txt` format

The manifest is plain text (`key=value`, one per line). The exact format used by the Manager is:

```text
manifest=1
version=4.1.0
rgh=AnyLink360_RGH.xex
xe=AnyLink360_XeUnshackle.xex
pp=AnyLink360_PeerPressure.xex
manager=AnyLink360_Manager.xex
sha256_rgh=<64 hexadecimal characters>
sha256_xe=<64 hexadecimal characters>
sha256_pp=<64 hexadecimal characters>
sha256_manager=<64 hexadecimal characters>
```

`version` is the release version (`major.minor.patch`). The four asset names and their SHA256 values are required. The Manager constructs each asset URL from the same `/releases/latest/download/` base. The old v4.0 release does not contain `update.txt`; the updater needs a release that includes it. Old v4.1.0 Managers that predate the PP variant ignore the extra `pp` keys and can still update the RGH/XE/Manager assets.

### FIRMWARE screen

Open **Settings → FIRMWARE (GITHUB)** and press **A**. The Manager:

1. Downloads `firmware.txt` from the same latest GitHub Release.
2. Downloads the `AnyLink360_firmware.pack` file named by the manifest.
3. Verifies `sha256_pack`, `size_pack` and the pack structure.
4. Extracts the firmware files to `Apps\AnyLink 360\firmware` on the same drive as the Manager/plugin (normally `Hdd1:`).
5. Shows how many files were installed. Reboot (or replug the Bluetooth dongle after boot) so the plugin loads the new firmware.

The firmware pack contains only redistributable `.bin`/`.hcd` files from the project's `firmware` directory (Realtek from `linux-firmware` and the Broadcom files already published with the project). It intentionally does **not** contain Xbox Wireless Adapter firmware (`02FE`/`02E6`) or files extracted from the Windows Driver Store. Those remain exclusive to the PC installer's **Bluetooth Dongle Firmware Tool**, which keeps working exactly as before. The Manager screen leaves any extra/custom files in the firmware directory untouched.

`update.txt` is not modified for firmware. The separate format is:

```text
manifest=1
version=1.0.0
pack=AnyLink360_firmware.pack
sha256_pack=<64 hexadecimal characters>
size_pack=<bytes>
files=<number of files>
```

The pack format is a small little-endian container (`ALFWPACK`, format version 1, file count, then name/data records). Only the Manager and `make_firmware_pack.ps1` need to understand it.

### Release packaging

After building the plugin and Manager, generate the release files with:

```powershell
manual_build.bat
manual_build_xeunshackle.bat
manual_build_peerpressure.bat
manual_build_manager.bat
manager_xex.bat
powershell -ExecutionPolicy Bypass -File .\package_release.ps1
```

`package_release.ps1` updates the Manager ZIP, the installer payload, rebuilds the PC installer, and then calls `make_update_assets.ps1` to generate `update.txt`, the plain `AnyLink360_Manager.xex`, all three plugin XEX files, `firmware.txt`, `AnyLink360_firmware.pack`, and a `dist\v<version>` folder. Upload `update.txt`, `firmware.txt`, the firmware pack, all three plugin XEXs and the plain Manager XEX to the same GitHub release; the Manager ZIP and PC installer stay available for initial installs. If XboxTLS/BearSSL sources change, rebuild their static library with `manual_build_xboxtls.bat` before the Manager build.

## Supported devices (summary)

- **Controllers:** PS3, PS4, PS5, Xbox One/Series, Original Xbox, Switch Pro, GameSir, 8BitDo, Flydigi Vader 4 Pro / Direwolf, GuliKit, iPega, Hitbox and fightsticks, PS3 guitars and drums, and most USB or Bluetooth controllers.
- **Bluetooth adapters:** CSR 4.0 / clones, TP-Link UB500 / UB500 Plus / UB600, ASUS USB-BT500, and many Realtek/Broadcom adapters. The AIC8800D80 combo adapter is experimental.
- **Audio:** Bluetooth headsets and speakers, USB headsets and DACs, 2.4 GHz wireless headsets, and 3.5 mm headsets connected to an Xbox One/Series controller (game/chat balance, equalizer, surround sound, mic test and on-screen mixer).
- **Keyboard and mouse:** USB keyboard and mouse in Aurora and in games.
- **Xbox Wireless Adapter for Windows** is supported. Its firmware (`02FE`/`02E6`) remains exclusive to the PC installer's Bluetooth Dongle Firmware Tool; the Manager firmware pack intentionally does not redistribute Microsoft's CAB/binaries or read the Windows Driver Store.
- **GameSir G7 Pro tip:** set it to **1000 Hz** in the GameSir app and save the profile.

Some controllers may need button remapping in **Manager → Controls → Remap**. How many Bluetooth devices work at the same time depends on your adapter.

## Bluetooth firmware: installer tool and Manager FIRMWARE screen

The Windows installer includes firmware upload for supported chipsets (for example Realtek RTL8761BU and several Broadcom adapters), and the Manager can download a redistributable firmware pack from GitHub. Neither is a **100% compatibility guarantee**:

- It only helps when the adapter's chipset and firmware revision are in the database.
- It cannot add a new controller protocol. Flydigi, Direwolf, Switch, PS4 and Xbox controllers need protocol support in the plugin.
- It does not cover combo Bluetooth + Wi-Fi adapters such as the AIC8800D80, and it does not change 2.4 GHz controller dongles.
- CSR 4.0 clones use ROM firmware; they need correct cold-boot timing and recovery, which v4.1 improves.
- The controller must be in the right mode and pairing mode.

Full details and the list of known limitations are in [COMPATIBILITY.md](COMPATIBILITY.md).

## Known limitations

- **Long-press RB to exit Aurora** to the stock dashboard and **long-press PS/Guide to power off** can register as a simple press when using a controller through AnyLink. Use the original Xbox 360 controller for those two system actions for now.
- Some low-cost Bluetooth adapters may still need to be unplugged and plugged in again after the console starts.
- If a controller is not detected while 240p is active, send `AnyLink360.log`, the t240 version and whether `hidmouse.xex` is loaded.
- The in-console updater needs a release with `update.txt`; the old v4.0 release does not include it. If the plugin XEX is locked by the loader, the update aborts and leaves the old file intact. The Manager embeds the current GitHub trust anchors; a future change of GitHub's certificate authority may require a Manager update.
- The **FIRMWARE** screen needs a release containing `firmware.txt` and `AnyLink360_firmware.pack`. It downloads a complete redistributable pack (about 1.55 MB) and replaces the base firmware files; it does not remove custom files and does not download Xbox Wireless Adapter firmware. Reboot the console after updating firmware.
- **Peer Pressure + pploader is experimental.** Peer Pressure does not officially support DashLaunch plugins, and pploader is a third-party loader. The variant can cause instability or boot problems. Peer Pressure updates can also require pploader to be reinstalled. The author is not responsible for bricked consoles, NAND damage, or data loss.

## Troubleshooting

- **A device does not appear or does not connect:** make sure it is in pairing mode and the Bluetooth adapter is connected. Then open **Manager → Bluetooth** and search again.
- **PS3 controller over Bluetooth:** plug it in by USB once with the Bluetooth adapter connected, then unplug it and press the PS button.
- **Bluetooth adapter not found at startup:** unplug it and plug it back in after the Xbox has started. Some low-cost adapters need this.
- **No internal HDD / USB-only install:** put AnyLink first in `launch.ini`, remove other plugins, and keep the USB with the plugin, Manager and `launch.ini` connected.
- **No controller in an OG Xbox game:** make sure the game is actually running through XeFu (`0xFFFE07D2`). The log should show `[XV] Modo Xbox clasico activado`; when the game reads input, it should also show `[XV] OG XInputdReadState ctx=0x10000005`. If the second line is missing, the emulator is not reaching the kernel input path; send the log.
- **Peer Pressure plugin does not load:** confirm that Peer Pressure and pploader are installed, that `Hdd:\PeerPressure\pploader.xex` exists, and that the active `pploader.ini` (USB root takes priority over HDD root) contains `PluginN = Hdd:\PeerPressure\AnyLink360.xex` inside `[Plugins]`. The file must not have a UTF-8 BOM. Reboot after editing it. Do not use `launch.ini`. The installer updates all accessible `pploader.ini` files; if the console does not boot after a plugin change, boot with a USB stick containing a clean `pploader.ini`.
- **FIRMWARE screen fails:** check `manager.log` for the `[FIRMWARE]` line. A missing `firmware.txt`/pack on the latest release, a bad SHA256, or no network aborts before writing. After a successful download, reboot the console (or replug the Bluetooth dongle after boot) so the plugin loads the new files. If the dongle still fails, check which firmware filename your chipset expects in `AnyLink360.log`.
- **Need help:** open an issue on [GitHub](https://github.com/Tupapa2712/AnyLink360/issues). Add `Hdd1:\Apps\AnyLink 360\AnyLink360.log` (or `Usb0:\...`), and `manager.log` if the problem is in the Manager.

## Support

If AnyLink 360 helped you, you can support future updates on Ko-fi:

☕ **https://ko-fi.com/tupapa2712**

## Credits

- **[t240.xex / 240p Dream](https://github.com/Tupapa2712/xbox360-240p-plugin)** (`Tupapa2712`) — 240p video and CRT-focused emulator frontend compatibility.
- **[AmpJack](https://github.com/Roasted-Codes/AmpJack)** (`Roasted-Codes`) — Xbox controller and headset audio features.
- **[UsbdSecPatch](https://github.com/InvoxiPlayGames/UsbdSecPatch)** (`InvoxiPlayGames`) — controller support on RGH/JTAG consoles.
- **[XInputCapsPatch](https://github.com/dispew/XInputCapsPatch)** (`dispew`) — controller capability reporting.
- **[hiddriver360](https://github.com/EinTim23/hiddriver360)** (`EinTim23`) — USB HID reference.
- **[linux-firmware](https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git)** — Bluetooth firmware files.
- **[Peer Pressure](https://github.com/grimdoomer/Xbox360PeerPressure)** (`grimdoomer`) and **[pploader](https://github.com/proferabg/pploader)** (`proferabg`) - experimental softmod/plugin-loader path.
- **[XboxTLS](https://github.com/JakobRangel/XboxTLS)** (`Jakob Rangel`) and **[BearSSL](https://www.bearssl.org/)** (`Thomas Pornin`) - modern TLS 1.2 and SHA256 for the Manager updater.

## Thanks

- **[sebastian09781 — Blue360](https://github.com/sebastian09781/Blue360)**
- **[TommyNps — bt360-main_clone_fix](https://github.com/TommyNps/bt360-main_clone_fix-1.0)**
- Everyone on Reddit and GitHub who tested builds and shared logs, including the 360 Slim USB-only test with CSR 4.0 and PS4.

## Disclaimer

Tested on real Xbox 360 consoles, but every setup is different. Use this software **at your own risk**. I am not responsible for bricked, damaged or corrupted consoles. This includes the **experimental Peer Pressure + pploader variant**: Peer Pressure itself modifies NAND and HDD security sectors, Peer Pressure does not officially support DashLaunch plugins, and installing AnyLink through pploader can cause instability or prevent the console from booting. I accept no liability for bricked consoles, NAND damage, or data loss.
