# Fix OG Xbox (XeFu) input — 2026-12-16

## Investigacion

- Se reviso hiddriver360 (EinTim23 y forks). Su commit `7acf150` ("Support OG
  Xbox games") solo mueve el buffer de trampolines a `.text` para que XeFu
  permita ejecutar los hooks. En AnyLink los stubs `Stub_*` ya estan en `.text`
  (verificado en `AnyLink360_RGH.dll` y en las secciones Code del XEX), asi que
  ese punto ya estaba cubierto.
- Se analizaron los imports XEX de todas las versiones oficiales de XeFu
  (`xefu.xex`, `xefu1_1`, `xefu2`, `xefu3`, `xefu5`, `xefu6`, `xefu7`,
  `xefu7b`). Todas importan exactamente las mismas funciones de entrada:
  - `xam.xex@400` `XamInputGetCapabilities`
  - `xam.xex@401` `XamInputGetState`
  - `xam.xex@402` `XamInputSetState`
  No importan `XInputdReadState` (kernel 486) ni `XamInputGetCapabilitiesEx`
  (685) directamente.
- v4.1 desactiva el hook de `XamInputGetState` (401) en titulos Xbox clasica
  (`g_ogTitleMode`) y depende de la ruta XAM original -> kernel
  `XInputdReadState`, igual que hiddriver360. El primer intento de arreglo
  (activar el hook 401 en OG) se revirtio tras el anillo rojo; ver seccion
  "Correccion del anillo rojo" mas abajo.

## Cambios finales (solo `src/xinput_virtual.cpp`)

1. `BindSlot` acepta el bind si XAM escribe un indice de jugador valido
   (`assigned < 4`) aunque el valor de retorno no sea 0, como hiddriver360.
2. `Hook_XInputdReadState` minimo y seguro dentro de XeFu (ver segunda seccion).
3. Diagnostico pasivo desde `Xv_Tick` (hilo principal):
   `[XV] Modo Xbox clasico activado (pads activos=N)` y
   `[XV] OG XInputdReadState virtual OK (lecturas=N)`.

## Builds

- `BUILD_OK_RGH`, `BUILD_OK_XEUNSHACKLE`, `BUILD_OK_PEERPRESSURE`.
- Copias actualizadas en la raiz y en `installer\payload.zip`; instalador de
  Windows republicado en local y assets de `dist\v4.1.0` regenerados.
- Sin cambios en Manager ni en `Versión 4.0`. Sin push a GitHub.

## Instalador: selector de origen (2026-12-16)

- En el paso 1 se anadio "Origen de los archivos (online / local):" con dos
  opciones:
  - "Ultima version de GitHub (recomendado)": comportamiento anterior (descarga
    plugin + Manager de la ultima release, verifica SHA256; si falla usa el
    payload integrado).
  - "Archivos locales incluidos en el instalador (sin conexion)": no contacta
    GitHub y usa directamente el payload integrado en el .exe.
- Traducido a los 7 idiomas del instalador.
- Solo cambio `installer/src/AnyLink360Installer.cs`; instalador republicado en
  local (`AnyLink360_Installer.exe`, `installer\publish`, `dist\v4.1.0`).

## Correccion del anillo rojo (2026-12-16, segundo intento)

Log analizado: al entrar en `0xFFFE07D2` con el mando PS3 por BT activo se
registro `[XV] Modo Xbox clasico activado (pads activos=1)`, luego
`[XV] OG XInputdReadState ctx=0x10000005` y `[TITLE] 0xFFFE07D2`; justo despues
la consola se congelo con anillo rojo.

Causa: `Hook_XInputdReadState` (hook de kernel que XeFu invoca de forma real)
llamaba a `LogInfo` (apertura/escritura de archivo en HDD) y a
`MmIsAddressValid`/`GetCurrentThreadId` dentro del propio hook. En modo Xbox
clasico ese contexto no admite esas llamadas y la consola termina en cuelgue/
bugcheck. hiddriver360 mantiene su hook de kernel minimo (solo memoria).

Cambios en `src/xinput_virtual.cpp`:
- `Hook_XInputdReadState` es ahora minimo: sin logs, sin `EnterCriticalSection`
  ni `GetCurrentThreadId`/`MmIsAddressValid`; solo lee el pad virtual y
  escribe la salida. Ademas sirve unicamente los contextos exactos
  0x10000005..0x10000008 (sin alias generico).
- Se restaura el bypass de `Hook_XamInputGetState` en titulos OG (XeFu usa la
  ruta original XAM -> kernel `XInputdReadState`, igual que hiddriver360).
- Diagnostico pasivo: el hook solo incrementa `g_ogServedReads`; `Xv_Tick`
  (hilo principal) imprime una vez `[XV] OG XInputdReadState virtual OK (lecturas=N)`.

## Vibracion en juegos OG (2026-12-16, tercer ajuste)

Sintoma: la entrada ya funciona en Xbox clasica, pero el mando no vibra.

Analisis de xefu*.xex: XeFu importa `XamInputSetState` (xam@402) y lo llama
con `user = indice_puerto ^ 2` (el mismo mapeo que usa para `XamInputGetState`).
En el callback de rumble de XeFu el indice de puerto viene de otra estructura;
si no coincide con el usuario donde XAM tiene enlazado el pad virtual,
`Hook_XamInputSetState` no encontraba slot y la vibracion se perdia.

Cambios en `src/xinput_virtual.cpp`:
- `Hook_XamInputSetState`: en modo OG, si el usuario pedido no esta enlazado a
  un pad virtual y XAM original devuelve error (no hay mando nativo en ese
  puerto), se redirige la vibracion al primer pad virtual activo.
- Diagnostico pasivo desde `Xv_Tick` (hilo principal, nunca desde el hook):
  `[XV] OG XamInputSetState capturado (llamadas=N, ultimo L=... R=...)` y
  `[XV] OG rumble enviado (src=2 L=... R=...)`.
- El formato del Output Report 0x01 de PS3 por BT se verifico contra Blue360:
  es identico (0xA2 + reporte 0x01, motor derecho on/off y fuerza del izquierdo
  en el byte 6).

## Escala de vibracion OG (2026-12-16, cuarto ajuste)

Log nuevo: `[XV] OG XamInputSetState capturado (llamadas=3, ultimo L=0 R=0)` y
`[XV] OG rumble enviado (src=2 L=54 R=0)`. Es decir, XeFu si entrega la
vibracion y el backend BT la recibe, pero el valor de fuerza llega en escala de
8 bits (54) y los backends esperan rango XInput de 16 bits (0..65535):
`left >> 8` daba 0 y por eso no vibraba ningun mando.

Cambio en `src/xinput_virtual.cpp` (`Xv_Tick`):
- En modo OG, si `left`/`right` esta en 1..255 se normaliza con `* 257`
  (255 -> 65535, 54 -> 13878). Si el valor ya viene en 16 bits (>255) se deja
  igual. Aplica a todos los backends (USB, BT, BLE, AmpJack/GIP) porque la
  conversion se hace antes de repartir la vibracion.

## Refuerzo de vibracion (2026-12-16, quinto ajuste)

Sintoma: la vibracion ya funciona en OG pero se siente muy debil.

Log: `[XV] OG XamInputSetState capturado (llamadas=1, ultimo L=0 R=0)` y
`[XV] OG rumble enviado (src=2 L=18349 R=0)` (28 % del rango 16 bits).

Cambio en `src/xinput_virtual.cpp` (`Xv_Tick`):
- En modo OG, tras normalizar valores 1..255 a 16 bits, se aplica un refuerzo
  x3 con tope en 65535 (18349 = 28% -> 55047 = ~84%, cerca del 80% normal de
  un mando 360). Solo afecta a titulos Xbox clasica; los valores ya altos se
  saturan al 100%.
- Referencia: XeFu entrega a XamInputSetState el mismo valor que a un mando
  360 original (16 bits por motor; el mando usa el byte alto 0..255). No hay
  un porcentaje fijo de juego: 70-100% es vibracion fuerte normal, 40-70%
  media y 10-30% suave.
- El log de `OG rumble enviado` ahora incluye tambien los valores crudos
  (`raw L=... R=...`) para diagnostico.

## Pendiente de probar en consola

- Partida de Xbox clasica con mando PS4/PS3/BT (cualquier pad que pase por
  AnyLink) en RGH y en ABadAvatar+XeUnshackle.
- En el log deben verse, al entrar al juego:
  `[TITLE] 0xFFFE07D2 ...`, `[XV] Modo Xbox clasico activado (pads activos=1)`
  y `[XV] OG XInputdReadState virtual OK (lecturas=N).` sin congelarse la consola.
