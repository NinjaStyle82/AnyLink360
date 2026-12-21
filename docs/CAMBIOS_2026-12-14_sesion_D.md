# AnyLink 360 v3.0 — Correcciones (sesión 2026-12-14, turno final)

Base: `Versión 3.0 open code`. Compilado y copiado en esta carpeta.

## Log analizado (ABadAvatar + XeUnshackle)

- El **Switch Pro ya se anuncia y empareja por Bluetooth** (el arreglo del parser
  de Inquiry de la sesión anterior funciono): `Pro Controller [88:32:65:8C:2C:58]
  CoD=0x002508`, SSP completo, `Link Key` guardada, `Encryption Change OK`,
  `slot 0 listo (familia=Switch Pro campos=0)`.
- Pero el mando seguia mandando `3F 00 00 08 00 80 00 80 00 80` (informe simple
  0x3F de 12 B), nunca llegaba el informe completo 0x30. Por eso las entradas
  salian locas: el 0x3F se decodificaba con el camino generico.
- El **DualShock 3 solo aparece por USB** en el log (`handshake DS3 0xF4 OK`), no
  hay intento por Bluetooth: el DS3 no responde a un inquiry normal. Necesita que
  se le escriba la direccion BD del host por USB (sixpair).

## 1. Switch Pro (bt_hid.cpp)

- `SendSwitchProSubcmd`: ahora envia el reporte de salida 0x01 **completo de 50
  bytes HIDP** (0xA2 + report id + contador + 8 de rumble + subcomando + dato +
  relleno). Antes mandaba 13 bytes y el mando ignoraba el subcomando 0x03 0x30,
  quedandose en modo simple 0x3F. Devuelve bool.
- `SendFamilyHandshake`: si algun envio falla (creditos ACL llenos con A2DP
  activo), `handshakeSent` se limpia para reintentar.
- `BtHid_Tick`: mientras el Switch no haya enviado ningun 0x30, se reenvia el
  subcomando `0x03 0x30` cada 1 s (antes solo se reintentaba si no habia llegado
  ningun informe, y el 0x3F llegaba de inmediato: nunca se reintentaba).
- `HandleHidIntrData`: los informes simples `0x3F` del Switch se ignoran hasta
  que llegue un `0x30` (ya no se decodifican como genericos). Tambien se
  reconoce el Switch por el propio `0x3F` de 12 bytes si no se resolvio el nombre.
- Cuando llega un `0x30` se marca `switchFull=1` y se decodifica con
  `DecodeSwitchPro` (sticks de 12 bits).

## 2. DualShock 3 por Bluetooth (sixpair por USB)

- `usb_bt_driver.h/.cpp`: nuevo `BtDriver_GetLocalBdAddr()` para obtener el
  BD_ADDR del adaptador BT activo.
- `usb_hid.cpp`: al conectar un DualShock 3 por USB se envia, ademas del
  handshake 0xF4, el comando **sixpair** (`HID SET_REPORT` feature 0xF5, 8 bytes:
  `01 00` + MAC del adaptador en orden legible) a la interfaz HID (y a la 0 si
  falla). Con esto el DS3 queda apuntando a este adaptador y puede emparejar por
  Bluetooth al pulsar PS.
- Procedimiento para el usuario: con el adaptador USB-BT conectado, enchufar el
  DS3 por USB una vez (se registra el sixpair), desconectarlo y pulsar el boton
  PS. El log mostrara `[HID-USB] slot N: sixpair master BD_ADDR OK -> <MAC>.`
- OJO: la MAC que se graba en el DS3 es la del adaptador BT **activo en ese
  momento**. Si se alterna entre el CSR y el UB500 hay que repetir el enchufe USB
  con el adaptador que se vaya a usar (el DS3 solo apunta a uno).
- Si el log dice `sixpair omitido (adaptador BT aun sin BD_ADDR)`, el adaptador
  no estaba listo al enchufar el DS3: esperar a `[BT] Adaptador listo...` y
  repetir el enchufe USB.

Nota: el log aportado por el usuario era de un build ANTERIOR a esta sesion: no
contiene ninguna linea `sixpair`, por lo que el procedimiento de enchufar el DS3
una vez no pudo funcionar con el.

## Builds

- `BUILD_OK_RGH`, `BUILD_OK_XEUNSHACKLE`.
- `installer/payload.zip` y `AnyLink360_Installer.exe` actualizados.
- Binarios en la raiz: `AnyLink360_RGH.xex`, `AnyLink360_RGH_JTAG.xex`,
  `AnyLink360_XeUnshackle.xex`.

## Pendiente de probar en consola

- Switch Pro por BT: verificar que el log muestra `raw report ... 30 ...` y que
  los sticks responden.
- PS3 por BT: enchufar una vez por USB con el dongle BT activo y luego pulsar PS;
  verificar `sixpair master BD_ADDR OK` y la conexion entrante.
