# AnyLink 360 v5.2.0 — Informe de mejoras y correcciones

## Release local

- **Versión:** 5.2.0
- **Build:** `20261222-2225+47f8e7f3`
- **Paquete:** `dist\v5.2.0`
- **Estado:** compilado y empaquetado localmente para pruebas en consola. Sin push, release ni publicación en GitHub.

## Mejoras y correcciones incluidas

### Controles y HUD

- **#58 (Aurora/Nova):** la IAT de `hud.xex` ya solo engancha `714` y `745`; los ordinales `855/857/858/867/863/802/421` quedan intactos. El renombrado usa un trampolín encadenado sobre `xam.xex@855`, en un stub propio `.text`, instalado tras el asentamiento y limitado a proceso distinto de título.
- **Panel verde `HUD_ANYLINK_VOL`:** `g_pic` solo se actualiza con un fetch válido (`decode_fetch == SK_NONE`), y al abrir el panel se invalida el canvas/dibujado previo para forzar redibujo limpio tras Aurora → Manager → Aurora.
- **Panel verde:** se mantiene el arreglo `g_pic` y la invalidación de canvas; se añadió diagnóstico de `draws` visibles/ensure, `src`, `scan`, `pres` y `scan_pitch`. El intento experimental `src=4` se retiró porque bloqueaba/crasheaba la consola al abrir Audio y micrófono. Ahora, tras abrir el overlay se esperan 280 ms y se comprueba con `HudVisibilityPolicy_Confirmed` si `ensure` encontró/redibujó el panel en scan-out; solo si hay evidencia se mantiene la barra verde. Si no la hay, se oculta y se abre automáticamente el diálogo nativo de volumen, de modo que las opciones de sonido siempre son funcionales.
- **Ruta scan-out GPU segura (build 1348):** el log mostró que a 640x480 `vis_draws` subía pero `ensure_skips` también y `scan_agree` no avanzaba: el HUD dibujaba en buffers que no se escanean. `ensure_scanout()` detecta ahora el overlay verde activo y, si el scan-out no está en `g_fronts`, construye un fetch con la geometría válida de `g_pic` y la base **GPU** `0xE0000000 + D1GRPH_PRIMARY_SURFACE_ADDRESS`, previa validación de alineación y `D1GRPH_PITCH`. No usa el alias CPU de xbdm que provocó el crash de `src=4`.
- **Guardado de configuración:** debounce de 800 ms para cambios interactivos de volumen; link keys y Guardar del Manager siguen siendo inmediatos/síncronos.
- **Thunks indirectos:** `InstallChainedIatHook` ya no reescribe instrucciones `lwz`; solo parchea el slot, evitando romper hooks de Nova/Aurora/FSD.

### Mandos

- **#60 PowerA PS3 RF (`20D6:576D`):** añadida la salida PS3 (`SET_REPORT 0x01`, 48 bytes) para LEDs y motores, manteniendo el decoder de entrada genérico que ya funcionaba. Debe habilitar la vibración del PowerA 1427441-01.
- **#56 mandos cableados al arranque:** la sonda fría HID ahora cubre HORI, Sony PS3/DS4/DualSense, Nintendo Switch Pro/Joy-Con, Steam por cable, PowerA, PDP, Mad Catz, 8BitDo, Brook y adaptadores PS1/PS2. Si ya estaban conectados al cargar el plugin, se resetea quirúrgicamente su nodo para que vuelvan a enumerarse. Nunca toca Microsoft `0x045E`, hubs, almacenamiento, audio, Bluetooth ni nodos activos.
- **#49 Xbox One 1537:** integrado el handshake GIP v1 RSA-2048 (certificado DER, PKCS#1 v1.5, `HOST_SECRET`/`HOST_FINISH`) manteniendo intacto v2 ECDH. El vector RSA coincide byte a byte con `cryptography`; falta validación con mando real.

### Ethernet USB y cloud gaming

- **Reintentos Ethernet en frío:** corregido el contador que daba por agotada la sonda tras el primer fallo; ahora se ejecutan los intentos espaciados de la política y se registra `motivo=`.
- **#59 NIC/RTL8153:** corregido `NicDoGetOpt(0x2F00)` para devolver longitud 6 (`CEnetAddr`), y `AttachExistingRetailTitleUser` ahora recorre todos los usuarios `CNicUser` en vez de detenerse en el primero.
- **Límite honesto:** no se cambió el buffer DMA de 2,13 MiB ni la secuencia CDC→Vendor del RTL8153 por falta de evidencia segura; el anillo rojo de GodStix/NexusPlay y #59 siguen pendientes de confirmación en hardware.
- **GodStix / base address:** `GodStixTools.xex` ocupa `0x91D00000`, la misma base de AnyLink. Se probaron `0x91F00000` (ocupada por `xbdm.xex`; el plugin no cargaba) y `0x91B00000` (el plugin cargó, pero el RROD de GodStix persistió). El build final vuelve a la base canónica **`0x91D00000`** exigida por el procedimiento de Release. La colisión de Load Address no resolvió el RROD; GodStix sigue pendiente y no se anuncia como corregido. NexusPlay está en `0x82000000`; su anillo rojo también sigue pendiente de confirmar.

### Instalador, Manager y actualizaciones

- **Instalador PC:** eliminada por completo la opción “Firmware-only upload” y su lógica; la instalación normal de firmware y settings sigue intacta.
- **Manager:** incluye su `ANYLINK_BUILD_ID`, lee `build=` de `update.txt` y muestra el modal de actualización si cambia la revisión aunque la versión siga siendo 5.2.0. El modal muestra las revisiones local y remota.
- **Actualizador integrado por revisión (build 1446):** `DoUpdate()` ya no decide solo con `man.version > local`; ahora `ParseManifest()` guarda `build=`, `ReadPluginMarkers()` lee `ANYLINK_BUILD_ID=` del XEX del plugin y `NeedManager/NeedPlugin` usan `LaunchIni_IsSameVersionNewRevision()`. Si el Manager o el plugin tienen otra revisión de la misma v5.2.0, el actualizador descarga el Manager/plugin correspondiente. Cuando build local y remoto coinciden, el aviso de inicio no salta y la pantalla de actualización muestra «Ya tienes la última versión (v5.2.0)».
- **Botón A del aviso de inicio (build 1459):** el aviso llamaba a `OpenInstallerWizard(false, true)`, que solo reinstalaba plugin/firmware y dejaba el Manager viejo; por eso el Manager replicaba el aviso. Ahora llama a `StartUpdateFromUi()`, que usa el actualizador por versión+build y sí reemplaza también el Manager. Una vez instalado el Manager 1459, el aviso no vuelve a salir cuando el build local coincide con `update.txt`.
- **Compatibilidad automática GodStix cloud (build 2225):** al detectar el título de juego en la nube `0xFFFF011D`, se pausan automáticamente HUD/VdSwap, panel rápido de Guía, hooks de voz XVoiced y captura MEC (`hud_quiesce`, `GuidePanel_SetEnabled(false)`, `xv_quiesce`, `xg_quiesce`). Al salir del título se reanudan. Ethernet/USB, Bluetooth, HID y el mapeo de mandos permanecen activos. No requiere editar `config.ini`.
- **Versión visible del Manager:** el badge del Instalador/Wizard dejó de ser el texto fijo `v5.1 WIZARD`; ahora se genera desde `ANYLINK_RELEASE_VERSION_STR` y muestra `v5.2.0`.
- **Instalador todo-en-uno heredado de 5.1:** idioma/configuración inicial, detección de hack, escaneo de `launch.ini`, limpieza de conflictos, instalación de firmware/assets y desinstalador PC.
- **Otros controles heredados:** GIP v1/v2, modo guitarra, Steam Controller, Xiaomi BT, PS3, Switch, KBM y audio USB/Bluetooth 5.1/7.1.
- **Audio Bluetooth:** el auto-reconnect intenta primero el último dispositivo de audio guardado y rota a los demás como respaldo si está apagado. Si el mismo dispositivo inicia la conexión entrante, se cancela cualquier page saliente pendiente y se acepta su Connection Request con su CoD/rol guardado.

## Validación

- Harness host sobre `Versión 5.2`: **4.651 checks, 0 fallos**.
  - `usb_enet_test`: 403
  - `test_time_layout`: 512
  - `test_guitar_mode`: 11
  - `test_stability`: 3438
  - `test_v5_fixes`: 287
- `stamp_build_id.ps1 -VerifyOnly`: correcto.
- `xextool -l`: `Load Address: 91D00000` en RGH, RGH_JTAG, XeUnshackle y PeerPressure.
- `SHA256SUMS.txt`: 11 entradas, 0 discrepancias.
- Los XEX y el Manager contienen el build `20261222-2225+47f8e7f3` y la cadena de versión `5.2.0`.

## Hashes del paquete

| Archivo | SHA-256 |
|---|---|
| `AnyLink360_RGH.xex` | `cdd2136da86cdfd43c09d5b191162ebfe0e2d7516f35cacc914dd23009137baa` |
| `AnyLink360_XeUnshackle.xex` | `9c863f72f00ac729d52e5a61866aba4885190dc4cfb0f867a02e06a3d23e3426` |
| `AnyLink360_PeerPressure.xex` | `826d272604c93c0b2228bf12c06411d5efabc9f361989093ae4517df3a03a32e` |
| `AnyLink360_Manager.xex` | `92cb99867852152ad964265885216175397bccb007c8257d81246bd37ac62bcb` |
| `AnyLink360_Installer.exe` | `4ddf30a27552dedc0330a43dcbdd002cdf5ec96455c61b91fbc84408a30572b7` |
| `AnyLink360_Manager_v5.2.zip` | `cb82042c14c08e851d415f0d40cec8f3eec7d94dd08f7e15644e5db1200ff400` |
| `update.txt` | `d3923744747c0b35491afbe2d61e92b7e01170938dae78d3b3ca061cd0357ed0` |

## Pendiente de pruebas en consola

1. Aurora: abrir Guía y confirmar que Aurora Home, File Manager, barra inferior y temperatura siguen visibles; AnyLink debe abrir su panel.
2. Audio/micrófono: la barra verde debe aparecer y redibujarse tras Aurora → Manager → Aurora; revisar `draws` y menos escrituras de `config.ini`.
3. PowerA 1427441-01: probar vibración con el dongle RF.
4. HORI PAD 3 TURBO, DS4 y Switch Pro ya conectados al encender: deben reconocerse sin reconectar.
5. GodStix/NexusPlay y #59 con RTL8153: si persiste el fallo, probar con `usb_eth_enabled=0` y luego `safe_mode=1`.
6. Manager: comprobar el aviso cuando exista un `update.txt` remoto con `5.2.0` y un `build=` distinto.
7. Enviar `Hdd:\Apps\AnyLink 360\AnyLink360.log` con `build=20261222-2225+47f8e7f3`.

## Auditoría final de consistencia (2026-12-22)

- Versión interna `ANYLINK_RELEASE_VERSION = 0x00050200` / `5.2.0`; build `20261222-2225+47f8e7f3` en fuentes, XEX y Manager.
- Base XEX `0x91D00000` en las 4 variantes, fuera del rango de `GodStixTools.xex` (`0x91D00000`).
- Confirmado en código: IAT `hud.xex` solo `{714,745}`, trampolín `xam@855`, protección de thunks `lwz`, retirada completa de `src=4`/`g_overlay_src_saved`, diagnóstico HUD ampliado, debounce de `config.ini`, salida PS3 PowerA, allowlist HID fría #56, cancelación de page saliente para conexión entrante, rotación de audio como respaldo, badge dinámico del Manager y comparación por `build=`.
- `HUD_ANYLINK_VOL`: el crash se corrigió retirando `src=4`. La barra verde solo permanece si `pres/ens/scan` confirman que tocó scan-out; si no, hay fallback nativo de volumen. La confirmación en hardware de que la barra verde se mantiene sigue pendiente con el nuevo log.
- `GodStix`: RROD **no resuelto**. La hipótesis de colisión de Load Address se probó con `0x91F00000` (falló por `xbdm.xex`) y con `0x91B00000` (el plugin cargó, el RROD persistió); se vuelve a la base canónica `0x91D00000`. `NexusPlay`: `NexusLink.xex` en `0x91600000`, `default.xex` en `0x82000000`; pendiente de confirmar.
- **GodStix durante la prueba con base 91B (log 13:46):** el plugin 1325 cargó correctamente y el Manager enganchó IPC. GodStix abrió el título `0x05AB81F0` y el plugin seguía con heartbeat 26 s después; el reinicio/RROD ocurrió después, no al cargar el plugin. La hipótesis de que 640x480/480i fuera la causa es **incorrecta**: el usuario confirma que 480i funcionaba antes. El RROD de GodStix sigue pendiente de una causa distinta. El dato de `scan=8667/576`, `skips=97` a 640x480 se usó para la ruta scan-out GPU del panel verde, no como excusa de resolución para GodStix.
- **Correlación Ethernet / GodStix:** en los 2 lanzamientos registrados que terminaron en reinicio, USB Ethernet estaba activo, `Interfaz USB Ethernet operativa`, enlace 1000 Mbps. No hay caso de control con ENET apagado; es correlación 2/2, no causalidad probada. No se desactiva Ethernet. En `AttachExistingRetailTitleUser` el escaneo cacheaba `Next` antes de adjuntar; `EnsureUsbEnetUser` puede disparar `NotifyLinkStateChanged()` y crear/retirar `CNicUser`. Ahora se re-escanea desde la cabeza tras cada attach, manteniendo el attach de todos los usuarios retail sin punteros obsoletos. Incluido en el build final 1416.
- Tests host finales: **4.651 checks, 0 fallos**. `SHA256SUMS.txt`: 11 entradas, 0 discrepancias. `BUILD_ID_VERIFIED` correcto.
