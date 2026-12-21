# AnyLink 360 v3.0 — Correcciones (sesión 2026-12-14, noche)

Base: `Versión 3.0 open code`. Todo compilado y sobrescrito en esta carpeta.

## 1. Aurora en ABadAvatar: "0 de 0" juegos al volver del Manager

Causa probable (corregida): al salir del Manager se lanzaba Aurora con una ruta
fija de fallback porque el `Default=` de `launch.ini` no se podia abrir. Los
`launch.ini` de DashLaunch suelen usar los alias `Usb:\...` / `Hdd:\...`; en el
proceso del Manager solo existen los enlaces `Usb0:`/`Usb1:`/`Hdd1:`, asi que
`fopen("Usb:\\Aurora\\Aurora.xex")` fallaba y se caia a `kDashPaths`, que podia
lanzar OTRA copia de Aurora (otra carpeta/DB -> lista de juegos vacia; el gestor
de archivos si veia los archivos).

Cambios en `manager/manager_app.cpp`:
- Se leen TODOS los `launch.ini` posibles (Usb0:, Hdd1:, Hdd:) y se usa el primer
  `Default=` que apunte a un archivo que exista de verdad.
- Nuevo `ResolveExistingLaunchPath()`: prueba la ruta tal cual y, si el alias de
  unidad no existe, traduce `Usb:\` -> `Usb0:\` y `Hdd:\` -> `Hdd1:\`.
- Si un `launch.ini` de Usb0 existe pero su Default no resuelve, el fallback de
  rutas prioriza las Aurora de Usb0.
- Lista de rutas de respaldo ampliada: `Usb0:\Aurora.xex`, `Usb0:\Aurora 0.7b\`,
  `0.7b.2`, y equivalentes en `Hdd1:`.

## 2. Adaptador CSR 4.0 generico con audio entrecortado

El log mostro: `ACL=640B x 6` pero el quirk lo limitaba a `320B x 4`, lo que
dejaba `fpp=3` (paquetes cada 8 ms). El bucle de streaming duerme ~14-17 ms por
vuelta; con solo 1 paquete por vuelta el ritmo real era ~17.6 ms/paquete
(50 pkts en 881 ms) -> el audio se atrasaba/desbordaba constantemente. El UB500
con `fpp=7` (18.7 ms) no sufre esto.

Cambios en `src/usb_bt_driver.cpp`:
- `BT_QUIRK_FIXUP_BUFFER_SIZE` ya NO recorta el ACL a 320 B: se respeta el
  tamano util anunciado (se acota solo a 640 B) y el numero de buffers a 8. El
  arreglo del "adapter not ready" de los clones CSR era el warmup de 900 ms,
  no el tamano ACL.
- Ritmo A2DP: la tolerancia para "enviar ya" pasa de 1 ms a medio intervalo del
  paquete (cap 10 ms). Con FPP chico (CSR) cuando la vuelta llega tarde se
  emiten 2 paquetes en el mismo burst y se recupera el ritmo; con FPP grande
  (UB500) el comportamiento es practicamente igual.
- Raiz del problema de fondo: los creditos ACL ahora se recuperan tambien sin
  audio (parche de la sesion anterior, sigue).

## 3. PS3 (DualShock 3) y Switch Pro no conectaban por Bluetooth

Causa: el parser del evento HCI **Inquiry Result (0x02)** y **Inquiry Result
with RSSI (0x22)** leia los campos como matrices separadas (todos los BD_ADDR,
luego todos los PSRM...) cuando en realidad cada respuesta es un registro
intercalado de 14 bytes (PSRM en +6, CoD en +9, Clock_Offset en +12). Los
dispositivos que no responden con EIR (mandos clasicos PS3/Switch/pro
genericos) quedaban con direccion/parametros basura: no se podian conectar o no
se listaban bien.

Cambios:
- `ParseInquiryEvent` reescrito con offsets correctos (14 B/registro; variante
  Silicon Wave de 15 B en 0x22).
- `bt_stack.cpp`: nuevo `IsControllerNameHint()` — si el nombre del dispositivo
  delata un mando (controller/gamepad/playstation/dualshock/switch...) pero su
  CoD no es de periferico o es 0, se trata igualmente como HID (en
  `BeginConnection` y en `CONN_COMPLETE`). Antes se abria AVDTP (audio) y nunca
  se abrian los canales HID.

## Builds (esta sesion)

- `BUILD_OK_RGH`, `BUILD_OK_XEUNSHACKLE`, `MANAGER_BUILD_OK`, `MANAGER_XEX_OK`.
- `installer/payload.zip` actualizado y `AnyLink360_Installer.exe` republicado.
- Binarios finales en la raiz: `AnyLink360_RGH.xex`, `AnyLink360_RGH_JTAG.xex`,
  `AnyLink360_XeUnshackle.xex`, `AnyLink360_Manager_v3.0.zip`,
  `AnyLink360_Installer.exe`, `Apps\AnyLink 360 Manager\default.xex`.
