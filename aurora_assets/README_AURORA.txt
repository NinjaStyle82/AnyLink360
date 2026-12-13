AnyLink 360 - Aurora Assets (Title ID: FFFF3601)
=====================================================

Included RXEA .asset files (DXT5, native Xbox 360 format):
- GCFFFF3601.asset : Full Box Cover (900x600)
- BKFFFF3601.asset : Full Background Wallpaper (1280x720)
- GLFFFF3601.asset : Game Icon (128x128) + Banner (512x128)

Source PNG artwork:
- cover_full_900x600.png
- background_1280x720.png
- banner_512x128.png
- icon_128x128.png

Installation for Aurora Dashboard:
Copy the folder:
  GameData\
into your Aurora Data directory:
  <AuroraPath>\Data\GameData\

Both database-version folders are included so Aurora detects the assets on any
Xbox (Aurora uses <TitleID>_<Version> and the version can be 00000000 or 00000189):
  GameData\FFFF3601_00000000\   (version from the XEX header)
  GameData\FFFF3601_00000189\   (legacy/backward-compatible)

Aurora detects all cover, background, icon, and banner assets automatically
for AnyLink 360 Manager (Title ID FFFF3601).
