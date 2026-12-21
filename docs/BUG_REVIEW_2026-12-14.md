# AnyLink 360 v3.0 — bug review (2026-12-14)

Base: local `version 3.0` source and binaries. All work is performed only in this folder.

## Unique bugs to address

1. Console freezes when a Bluetooth controller and Bluetooth audio device are connected together.
2. Bluetooth audio stops after a while and does not reconnect.
3. Black screen when entering or leaving a game while Bluetooth audio is connected.
4. CSR 4.0 Mini (0A12:0001) stays at "BT adapter not ready" (GitHub #31).
5. Manager reports the plugin as active, but saving/deleting says "plugin not detected" and no log exists (GitHub #29/#30). The original #29 case and the first #30 case are already fixed in this v3.0 baseline.
6. FANTECH REVOLVER II WGP12 / iPega PG-9218 receiver (045E:028E, HID interface 00) pairs but never appears in P1–P4 and sends no input (GitHub #32).
7. RGH case where the adapter/log worked only once; later clean installs create no log and the adapter is not detected.
8. Mercusys MA530 (RTL8761BU): storage mount times out and firmware lookup falls back to `Hdd:` although files exist under `Hdd1:`.
9. Razer Wolverine V2 wired on RGH Trinity S repeatedly flashes its lights and never finishes initialization.
10. Logitech G203 + 8BitDo retro keyboard freeze the console after about a minute; XBGuard menu also loses all controller input while AnyLink is loaded.
11. TP-Link UB4A Bluetooth adapter does not work.

## Reddit duplicates / already-fixed reports (not new work items)

- dikdiamond's unnamed BT dongle not detected with plugin active: track with items 7/8 until hardware/log details exist.
- Content-Mark-2830 / Zinx777: plugin not loaded and no log; track with items 5/7.
- bzrail: installer replaced Aurora boot path; baseline already has firmware-only upload and safer `launch.ini` handling.
- Fix_09: Hitbox left stick used instead of D-Pad; baseline already has Left Stick → D-Pad remap.
- GameSir G7 Pro / Super Nova / Cyclone 2: fixes already present in the baseline.
- TP-Link UB500: baseline already includes the Realtek firmware fallback fix.
- RGH3 Xbox-logo boot freeze (GitHub #28): fixed in the baseline and confirmed working by the reporter.

## Non-bug requests (not included)

- Peer Pressure dashboard support and modern USB Wi-Fi adapters: feature requests.
- Controller recommendations, Xbox Wireless Adapter questions, and positive test reports: no defect to fix.

Reddit thread reviewed through the browser with newest comments first and nested replies expanded. Some deleted/unavailable comments cannot be retrieved; all visible report text was reviewed.

## Cambios aplicados en esta copia (v3.0 + correcciones)

### Estabilidad Bluetooth / audio (afecta a todas las consolas)
- Anillo ACL de 32 a 64 entradas y anillo HCI ampliado: menos perdidas al conectar mando + audio a la vez.
- Parseo de Bulk-IN y de eventos HCI agrupado (varios eventos por paquete), evitando bloqueos al recibir rafagas.
- Liberacion correcta del slot TRB en excepciones y recuperacion del HCI tras un error.
- Limite global de creditos ACL: no se satura el adaptador con varios dispositivos.
- AVDTP: cierre/abort/suspension de señalizacion desconecta el ACL viejo y limpia el estado (arregla el "audio se queda colgado").
- Razor/AVRCP: limite de rechazos para no inundar el log ni el aire.
- Voice hook: deteccion del dashboard por ruta completa de modulo (sin el truco de "60 s despues de arrancar").
- Pausa por cambio de titulo: se libera el MEC en todas las variantes al salir (menos pantallas negras al entrar/salir de juegos).
- Reconexion automatica: sin corte duro a los 3 fallos, backoff largo (180 s, >=120 s si hay HID) y reinicio al recuperar el adaptador.

### Adaptadores USB Bluetooth
- Mercusys MA530 (2C4E:0115, RTL8761BU) anadido a la base de chipsets.
- Busqueda de firmware en `appsDir`, `Hdd1:`, `Hdd:`, `Usb0:`..`Usb:`; si el firmware obligatorio falla ya no se marca `hciReady` (antes decia "listo" sin firmware).
- `SetAppsDir()` se conserva al inicializar el driver y, si la ruta llega tarde, se reintenta la carga de firmware.
- BLE: se elimina el bloqueo por "clon CSR"; ahora se pregunta al controlador (Read Local Features + LE Read Buffer Size) y solo se desactiva si no anuncia LE utilizable. BLE sigue siendo opcional en la configuracion.

### Mandos HID / GIP
- FANTECH/iPega 045E:028E: excepcion HID acotada al descriptor (no se blanquea el VID/PID). Se acepta el Report ID 0x01 delante del reporte XInput y, si el descriptor no es de mando, se fuerza `GAMEPAD`/`XINPUT` solo para ese receptor.
- Razer Wolverine V2 (1532:0A29): autenticacion GIP simple por modelo, sin cambiar el resto de mandos.
- HID compuesto: los decodificadores de teclado/raton/mando ahora ignoran reportes que no son de su tipo (antes un reporte de mando de 8 bytes podia leerse como teclado).
- Boot protocol restringido a tamanos exactos y solo para dispositivos de tipo teclado/raton (no para HID compuestos).

### Teclado/raton y XBGuard
- Carrera en la transferencia de interrupcion HID: contador de callbacks que bloquea el watchdog y el cierre hasta que el callback termina de leer el TRB.
- `KbmLock` ya no se espera indefinidamente desde los hooks de XInput: `g_pad` se publica con seqlock y los lectores nunca bloquean; el calculo de sticks sale fuera del lock.
- Hooks XAM: un `ERROR_SUCCESS` nativo siempre gana (no se pisa un mando fisico en reposo); `state == NULL` se reenvia al original; la ocupacion de puerto se consulta con `XamInputGetCapabilities`.

### Manager e instalador
- Estado IPC: no se informa "activo" hasta que el plugin responde; el Manager limpia el estado al fallar el sondeo.
- Instalador: conserva el slot de plugin que ya usaba AnyLink/BT360; si no hay slot libre aborta en vez de escribir un `launch.ini` sin plugin; ABadAvatar escribe en `Usb0:` y, si falla, intenta `Hdd1:`.
- Instalacion limpia: se borran tambien `boot.lock`, `seen_titles.txt` y logs rotados (`.old`).

### Pendiente de probar en consola real
Todo lo anterior compila (`BUILD_OK_RGH`, `BUILD_OK_XEUNSHACKLE`, `MANAGER_BUILD_OK`, `MANAGER_XEX_OK`, instalador publicado), pero requiere consola: convivencia mando+audio, reconexion tras suspender, MA530/UB4A/CSR, FANTECH 045E:028E, Wolverine V2, G203 + 8BitDo con XBGuard, y reinstalacion sobre una instalacion existente.

## Congelamiento a ~1 min al conectar BT (log del usuario, 2026-12-14)

Analisis del log (`AnyLink360.log`, UB500 2357:0604 + GM-12 audio + DS3 USB):
- El ultimo arranque termina en el 3er `HCI_Create_Connection` fallido al GM-12 apagado (`status=0x04` Page Timeout, t=35/55/100 s). El arranque anterior conecta el GM-12, entra en streaming A2DP a t=98 s y el log se corta a t=120 s.
- No hay excepcion ni timeout registrado: el hilo que se queda es el de interrupcion/USBD, no el bucle principal.

Correcciones aplicadas:
- Rearme Bulk-IN acotado a 3 pasos dentro del callback DPC (antes un `do-while` sin limite podia girar en DISPATCH_LEVEL si el dongle siempre tenia datos; el worker ya rearma si falta).
- Drenajes de eventos HCI/ACL del worker BT acotados por pasada (64) y en escaneo (32); `FlushHciEvents` acotado a 256.
- La sonda de capacidad LE solo se envia si BLE esta activado en la configuracion.
- Reconexion automatica de audio: backoff 30 s -> 60 s -> 180 s -> 600 s tras fallos seguidos, con log de cada fallo (antes 20/45/90/180 s y sin registro hasta el 3er fallo).
- Latido cada 60 s en el bucle principal (`[BT] latido ...`) para acotar donde se congela si vuelve a pasar.

Pendiente en consola: repetir con el GM-12 apagado (debe espaciar intentos y no congelar) y con GM-12 encendido + DS3 USB (streaming estable varios minutos). Si congela, el ultimo latido + las lineas previas diran el estado exacto.


