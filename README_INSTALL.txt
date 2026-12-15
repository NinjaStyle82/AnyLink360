======================================================================
AnyLink 360 v4.0 - Manual Install (English)
======================================================================

For most people, AnyLink360_Installer.exe is the easiest way to install.
This text is for manual installation.

1. CHOOSE THE RIGHT PLUGIN FILE
   - RGH / JTAG / RGH3: AnyLink360_RGH.xex
     (AnyLink360_RGH_JTAG.xex is the same build and also works.)
   - ABadAvatar + XeUnshackle: AnyLink360_XeUnshackle.xex

2. COPY THE PLUGIN
   Rename the file to AnyLink360.xex and copy it to:
   Hdd1:\AnyLink360.xex

3. COPY THE MANAGER AND ARTWORK
   Extract AnyLink360_Manager_v4.0.zip to Hdd1:\
   You should end up with:
   Hdd1:\Apps\AnyLink 360 Manager\default.xex
   Hdd1:\Apps\AnyLink 360 Manager\aurora_assets\...
   Hdd1:\Apps\AnyLink 360\xw.presets

4. ADD THE PLUGIN TO DASHLAUNCH
   Open launch.ini and add this line in a free slot:
   plugin1 = Hdd:\AnyLink360.xex
   (Use another free slot if plugin1 is already used.)
   Remove any older controller, Bluetooth or USB audio plugins.
   On ABadAvatar + XeUnshackle, launch.ini must be saved on the
   exploit USB drive (Usb0:\launch.ini).

5. REBOOT AND OPEN THE MANAGER
   Reboot the Xbox, open Aurora, and start "AnyLink 360 Manager".
   A green banner at the top means the plugin is active.

OPTIONAL: BLUETOOTH
   Bluetooth is only needed for Bluetooth controllers and audio devices.
   Plug in a supported USB Bluetooth adapter. If the adapter is not found at
   startup, unplug it and plug it back in after the Xbox has started.

PS3 CONTROLLER OVER BLUETOOTH
   With the Bluetooth adapter connected, plug the PS3 controller into the
   Xbox with a USB cable once. Wait a few seconds, unplug it, then press
   the PS button. Use the same Bluetooth adapter you will play with.

MANAGER SHORTCUTS
   Quick overlay (in a game or Aurora): hold LB + RB + BACK for about 1 second.
   Controller test: hold X to vibrate, hold START + BACK for 1 second to
   switch player, hold B to exit.
======================================================================
