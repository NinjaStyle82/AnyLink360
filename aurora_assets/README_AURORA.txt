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
   v5.1 Optimized HD (native Xbox 360 hardware DXT1/DXT5 compression, ~838 KB total):
   - GCFFFF3601.asset : Full Box Cover (900x600 DXT1, ~302 KB)
   - BKFFFF3601.asset : HD Background Wallpaper (1280x720 DXT1, ~454 KB)
   - GLFFFF3601.asset : Game Icon (128x128 DXT5) + Banner (512x128 DXT5, ~82 KB)
   - PNG fuentes: cover_full_1200x800.png, cover_front_600x849.png,
     background_1920x1080.png, banner_1024x256.png, icon_512x512.png/256/128/64.
   - Icono SPA del Manager (manager/icon.png, 64x64 optimizado <16 KB)
     incrustado en AnyLink360_Manager.xex.

   The Windows Setup (`AnyLink360_Installer.exe`) AND AnyLink 360 Manager itself
   automatically detect your real Aurora path from `launch.ini` (such as
   `AuroraLaunch\`, `Aurora\`, `Apps\Aurora\`, etc.) and replace any 2 KB
   stub `.asset` files inside `<AuroraDir>\Data\GameData\FFFF3601_*\`.

Manual Aurora Copy (only if needed):
   Find the `FFFF3601_<DbId>` folder inside `<AuroraPath>\Data\GameData\`
   and copy `GCFFFF3601.asset`, `BKFFFF3601.asset`, `GLFFFF3601.asset` into it.
