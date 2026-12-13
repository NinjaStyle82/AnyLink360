# Integración completa de AmpJack en AnyLink 360 v3.0

Estado: **COMPILADO E INTEGRADO** (RGH/JTAG, ABadAvatar+XeUnshackle y Manager).

## Arquitectura integrada (sin duplicidad)
1. **Capa puente y driver unificado (`src/ampjack_bridge.h/.cpp`):**
   - Comparte el único driver USBD de kernel (`src/usb_bt_driver.cpp`), el virtualizador único XInput (`src/xinput_virtual.cpp`, origen `XV_SRC_AMPJACK = 5`), la captura 6ch MEC (`src/audio_capture.cpp`), las notificaciones (`ShowConsoleNotification`), el logger (`LogInfo`) y el sistema seguro de trampolines PowerPC (`src/xbox_hooks.cpp`).
   - Asignación unificada P1–P4 (`aj_pad_alloc_slot` / `aj_pad_free_slot`) coexistiendo con Bluetooth, USB HID, DS4/DualSense y teclados/ratones.
2. **Protocolo GIP por cable (`src/ampjack/core/gip.c` + `src/ampjack/xbox360/xw_plugin.c`):**
   - Reclama exclusivamente interfaces GIP `FF/47/D0` IF0 (sin doble reclamo con `HidUsb`).
   - Autenticación ECDH P-256 (`micro-ecc`), rumble con escala de perfil XAM (`rumble_360.c`) y re-detención de seguridad (`XR_RESTOP_MS`), más audio bidireccional isócrono por el jack de 3.5 mm del mando Xbox One / Series X|S.
3. **Adaptador Inalámbrico Xbox / MT76 (`src/ampjack/core/mt76.c` + `dongle.c` + `xa_plugin.c`):**
   - Soporte para dongles `045E:02FE` (Slim 2017) y `045E:02E6` (Original 2015).
   - Requiere firmware externo `xone_dongle_02fe.bin` / `xone_dongle_02e6.bin` (no incluido; usar `get-firmware-xbox-wireless.ps1` y copiar a `Hdd1:\Apps\AnyLink 360\firmware\`).
4. **Suite de Audio DSP, HUD en pantalla y Team Voice (`voice_360.c`, `game_360.c`, `eq_360.c`, `surround_360.c`, `micdsp_360.c`, `mictest_360.c`, `side_360.c`, `hud_360.c`, `panel_360.c`, `settings_360.c`, `team_360.c`):**
   - Balance Juego/Chat MixAmp, volumen maestro, sidetone con protección anti-acoplamiento, mute de micrófono y puerta de ruido AUTO/AGC, prueba de micrófono integrada, ecualizador de 5 bandas + CUSTOM de 3 bandas (`xw.presets`), Surround Virtual 5.1 (SADIE II HRTF sobre captura MEC 6ch), panel HUD en juego (`Share + cruceta / bumpers`) y chat de voz LAN UDP (`Team Voice`, puertos UDP 3660 / puente PC).
5. **Audio experimental PS4 / PS5:**
   - DualShock 4 USB/BT (`ds4_audio_enabled=1`) y DualSense UAC1 permanecen intactos y coexistiendo junto a AmpJack.

## Restricciones técnicas verificadas en build 17559
- **Imports estáticos DLL:** únicamente `xboxkrnl.exe` en ambos binarios (`AnyLink360_RGH.xex` y `AnyLink360_XeUnshackle.xex`).
- **Base y ventana de memoria:** `LoadAddr = 0x91D00000`, `ImageSize = 0xF2000` (968.0 KB < límite seguro `0xF8000` / 1 MB) en ambas variantes, moviendo buffers grandes al heap bajo demanda.
