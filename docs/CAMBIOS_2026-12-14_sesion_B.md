# AnyLink 360 v3.0 — Correcciones (sesión 2026-12-14, tarde)

Base: `Versión 3.0 open code`. Todo compilado en esta carpeta.

## ABadAvatar / XeUnshackle

1. **Audio Bluetooth se entrecortaba y fallaba constantemente**
   - Se eliminó la liberación/registro del cliente MEC en cada transición de
     título de la variante ABadAvatar (`usb_bt_driver.cpp`). Ahora el MEC se
     mantiene estable y solo se suelta en `AnyLink360_PrepareExit()` (salida
     real del Manager). Antes, cada cambio de título (ABadAvatar) hacía
     `audioCapture->Shutdown()` + `Initialize()` mientras el A2DP seguía vivo.
   - Hilo worker BT subido a `THREAD_PRIORITY_ABOVE_NORMAL` para que la
     codificación SBC no se quede sin CPU.

2. **Dongle había que desconectarlo y reconectarlo al encender**
   - La sonda de arranque en frío ahora reintenta el acople directo
     (`AttachUsbDeviceInternal`) en cada sondeo (hasta 60 veces) y el
     `UsbdResetDevice` quirúrgico hasta 20 veces, con 4 s entre intentos.
     Antes cada uno se intentaba UNA sola vez en toda la vida del plugin; si
     la primera vez llegaba antes de que el dongle estuviera listo, quedaba
     muerto hasta reconectar a mano.

3. **Juegos y apps desaparecían al volver del Manager**
   - Al salir, el Manager ahora detecta si `launch.ini` vive en `Usb0:`
     (ABadAvatar) y en ese caso prioriza las rutas de Aurora de `Usb0:`.
     Antes, si no se podía leer el `Default=`, probaba primero
     `Hdd1:\Aurora\Aurora.xex`: si existía otra copia de Aurora en el HDD,
     abría su base de datos vacía y los juegos/apps desaparecían de la lista
     (solo quedaban visibles en el gestor de archivos).

4. **Panel de AmpJack no funcionaba**
   - El hook de VdSwap del HUD ya no exige `aj_has_any_device()`: se instala
     tras 15 s de arranque (como antes) y 3 s de título estable. Así el panel
     queda listo aunque el mando se conecte después o AmpJack no lo haya
     anotado aún.
   - Se habilitó el rescan de mandos GIP al arranque (`xw_bridge_boot_rescan`)
     también en la variante ABadAvatar. Antes solo existía en RGH, así que un
     mando Xbox con cable conectado al encender no era reclamado en
     ABadAvatar y el panel no funcionaba.

## Multi-dispositivo Bluetooth (todas las consolas)

5. **Congelamiento al minuto con varios mandos/audio BT**
   - `bt_stack.cpp`: la recuperación de créditos ACL ahora se ejecuta también
     SIN audio activo. Antes solo corría si `m_streamActive`; con varios mandos
     HID sin A2DP, un `Number of Completed Packets` perdido dejaba el contador
     clavado en el máximo y el gate de créditos bloqueaba TODA transmisión ACL
     (mandos sin responder).
   - `usb_bt_driver.cpp`: anillo de eventos HCI 32→64 y anillo ACL RX 64→128
     (menos pérdidas de completados/ACL con 2+ enlaces).
   - Comandos HCI (EP0) serializados con un `CRITICAL_SECTION`: el hilo worker
     y el hilo principal (IPC del Manager) pueden enviar comandos a la vez y
     el timeout del uno cancelaba la transferencia del otro.
   - Rearme de Bulk IN/Intr IN acotado (ya existente) se mantiene.

## RGH

- Incluidas las mejoras de créditos, anillos y serialización HCI (afectan a
  todas las variantes).
- El audio A2DP mantiene el MEC sin reinicios en RGH (mismo comportamiento que
  antes; la diferencia era solo en ABadAvatar).

## Manager: nuevas opciones

6. **Vibración** (`CFG_VIBRATION`, pantalla Config, 0-100 % en pasos de 10) e
   **Impulse Triggers** (`CFG_IMPULSE`, On/Off) para mandos Xbox One/Series
   por GIP.
   - Config: `vibration_scale` e `impulse_triggers` en `config.ini`.
   - IPC: ordinales 52-55 (`AnyLink360_Set/GetVibrationScale`,
     `AnyLink360_Set/GetImpulseTriggers`), exportados en `AnyLink360.def`.
   - Aplicación: `xinput_virtual.cpp` escala la vibración de todos los mandos
     (USB, BT, BLE, AmpJack) antes de enviarla; `rumble_360.c` apaga los
     motores de los gatillos cuando "Impulse Triggers" está en Off.

## Builds

- `BUILD_OK_RGH`, `BUILD_OK_XEUNSHACKLE`, `MANAGER_BUILD_OK`, `MANAGER_XEX_OK`.
- `installer/payload.zip` actualizado, `AnyLink360_Installer.exe` republicado.
- Binarios finales en la raíz de esta carpeta (`AnyLink360_RGH.xex`,
  `AnyLink360_RGH_JTAG.xex`, `AnyLink360_XeUnshackle.xex`,
  `AnyLink360_Installer.exe`, `AnyLink360_Manager_v3.0.zip`).
