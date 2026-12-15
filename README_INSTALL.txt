======================================================================
AnyLink 360 v4.1 - Manual Install (English)
======================================================================

For most people, AnyLink360_Installer.exe is the easiest way to install.
This text is for manual installation, including consoles with no internal
hard disk.

NOTE: The IPC protocol is compatible across v4.0 and v4.1, so an older
Manager can still attach to the new plugin. The installer tries to install
the latest plugin and Manager XEX from GitHub when it can reach the latest
release, verifies SHA256, and falls back to its embedded payload otherwise.
If you update manually, use the plugin and AnyLink360_Manager_v4.1.zip from
the same release to get all v4.1 fixes.

1. CHOOSE THE RIGHT PLUGIN FILE
   - RGH / JTAG / RGH3: AnyLink360_RGH.xex
     (AnyLink360_RGH_JTAG.xex is the same build and also works.)
   - ABadAvatar + XeUnshackle: AnyLink360_XeUnshackle.xex
   - Peer Pressure + pploader (EXPERIMENTAL): AnyLink360_PeerPressure.xex

2. COPY THE PLUGIN
   For RGH/JTAG and XeUnshackle, rename the file to AnyLink360.xex and
   copy it to the root of the storage you will use:
   - Internal hard disk: Hdd1:\AnyLink360.xex
   - No internal HDD / USB only: Usb0:\AnyLink360.xex
   For Peer Pressure, copy AnyLink360_PeerPressure.xex to:
   Hdd:\PeerPressure\AnyLink360.xex

   A 360 Slim with no hard disk was tested with everything on Usb0:.
   The Windows installer targets Hdd1:, so use this manual method for
   a USB-only console.

3. COPY THE MANAGER AND ARTWORK
   Extract AnyLink360_Manager_v4.1.zip to the same root:
   - Hdd1:\ for an internal hard disk
   - Usb0:\ for a USB-only setup

   You should end up with:
   Hdd1:\Apps\AnyLink 360 Manager\default.xex
   Hdd1:\Apps\AnyLink 360 Manager\aurora_assets\...
   Hdd1:\Apps\AnyLink 360\xw.presets
   (Use Usb0:\ instead of Hdd1:\ when you have no internal HDD.)

4. ADD THE PLUGIN TO DASHLAUNCH OR PPLOADER
   Open launch.ini and add AnyLink in a free slot. Put it FIRST if you
   can:
   plugin1 = Hdd:\AnyLink360.xex
   or, for a USB-only console:
   plugin1 = Usb0:\AnyLink360.xex

   Remove any older controller, Bluetooth or USB audio plugins.
   On ABadAvatar + XeUnshackle, launch.ini must be saved on the
   exploit USB drive (Usb0:\launch.ini).

   On Peer Pressure, do NOT use launch.ini. Open pploader.ini (USB root
   takes priority; otherwise HDD root) and add in a free slot:
   PluginN = Hdd:\PeerPressure\AnyLink360.xex

   Peer Pressure + pploader is EXPERIMENTAL. Peer Pressure does not
   officially support DashLaunch plugins, and loading AnyLink through
   pploader can cause instability or prevent the console from booting.
   Peer Pressure itself modifies NAND and HDD security sectors. You need
   Peer Pressure and pploader installed first. Use this variant at your
   own risk: the author is not responsible for bricked consoles, NAND
   damage, or data loss. Keep a USB stick with a clean pploader.ini for
   recovery. Peer Pressure also requires a compatible mechanical HDD.
   See README.md for details.

5. REBOOT AND OPEN THE MANAGER
   Reboot the Xbox, open Aurora, and start "AnyLink 360 Manager".
   A green banner at the top means the plugin is active.

   IN-CONSOLE UPDATE
   In the v4.1 Manager open Settings > ACTUALIZAR (GITHUB) and press A.
   It reads update.txt from the latest GitHub Release, selects the plugin
   variant reported by the active plugin (RGH, XeUnshackle or the
   experimental Peer Pressure variant), verifies SHA256 and replaces the
   plugin and Manager. A release must include update.txt and
   AnyLink360_Manager.xex for this to work. If the plugin is not active,
   the Manager reads launch.ini / pploader.ini / the usual paths; press X
   on the update screen to cycle RGH, XE or PP. The PC installer and this
   manual method remain available for first-time installs.

   FIRMWARE
   In the Manager open Settings > FIRMWARE (GITHUB) and press A. It
   downloads firmware.txt and AnyLink360_firmware.pack from the same latest
   GitHub Release, verifies the SHA256, and writes the files to
   Apps\AnyLink 360\firmware. Reboot the console afterwards. This pack
   contains only redistributable Realtek/Broadcom firmware; the Xbox
   Wireless Adapter firmware (02FE/02E6) remains exclusive to the PC
   installer's Bluetooth Dongle Firmware Tool.

OPTIONAL: BLUETOOTH
   Bluetooth is only needed for Bluetooth controllers and audio devices.
   Plug in a supported USB Bluetooth adapter. The CSR 4.0 clones and
   TP-Link UB500/UB500 Plus are supported. If the adapter is not found at
   startup, unplug it and plug it back in after the Xbox has started.

   The Bluetooth firmware tool helps supported radios, but it does not
   make every controller or 2.4 GHz dongle compatible. See
   COMPATIBILITY.md in the release for details.

PS3 CONTROLLER OVER BLUETOOTH
   With the Bluetooth adapter connected, plug the PS3 controller into the
   Xbox with a USB cable once. Wait a few seconds, unplug it, then press
   the PS button. Use the same Bluetooth adapter you will play with.

KNOWN LIMITATION
   Long-press RB to exit Aurora and long-press PS/Guide to power off can
   be seen as a simple press. Use the original Xbox 360 controller for
   those two system actions for now.

MANAGER SHORTCUTS
   Quick overlay (in a game or Aurora): hold LB + RB + BACK for about 1 second.
   Controller test: hold X to vibrate, hold START + BACK for 1 second to
   switch player, hold B to exit.
======================================================================
