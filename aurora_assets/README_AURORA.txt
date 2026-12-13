AnyLink 360 - Dashboard & Aurora Cover Art (Title ID: FFFF3601)
================================================================

1) Universal Dashboard Package (inside Manager folder — ALL Dashboards):
   nxeart  (STFS LIVE package for Title ID FFFF3601)
   Contains:
   - nxebanner.png (420x95)
   - nxebg.jpg     (1280x720 background)
   - nxeboxart.jpg (219x300 front box art)
   - nxecover.png  (900x600 full cover)
   - nxeslot.jpg   (420x320 slot banner)
   - Embedded 64x64 title icon

   Place `nxeart` directly inside `Apps\AnyLink 360 Manager\nxeart` next to
   `default.xex`. Compatible with Aurora, Freestyle Dash 3 (FSD3), NXE,
   Series360, XeXMenu, and any dashboard supporting Xbox 360 NXE art.

2) Native Aurora RXEA .asset files (placed in `Apps\AnyLink 360 Manager\aurora_assets\`):
   - GCFFFF3601.asset : Full Box Cover (900x600)
   - BKFFFF3601.asset : Full Background Wallpaper (1280x720)
   - GLFFFF3601.asset : Game Icon (128x128) + Banner (512x128)

   The Windows Setup (`AnyLink360_Installer.exe`) AND AnyLink 360 Manager itself
   automatically detect your real Aurora path from `launch.ini` (such as
   `AuroraLaunch\`, `Aurora\`, `Apps\Aurora\`, etc.) and replace any 2 KB
   stub `.asset` files inside `<AuroraDir>\Data\GameData\FFFF3601_*\`.

Manual Aurora Copy (only if needed):
   Find the `FFFF3601_<DbId>` folder inside `<AuroraPath>\Data\GameData\`
   and copy `GCFFFF3601.asset`, `BKFFFF3601.asset`, `GLFFFF3601.asset` into it.
