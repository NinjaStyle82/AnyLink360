#pragma once

#include "bt_chipset_db.h"

static const int kMaxSavedBtDevices = 16;

// Tipo de dispositivo Bluetooth. Cada categoria tiene su propio flujo:
// audio -> A2DP/HFP; gamepad/teclado/raton -> HIDP (Fase 2). Nunca se mezclan.
enum BtDeviceKind {
    BT_KIND_UNKNOWN  = 0,
    BT_KIND_AUDIO    = 1,
    BT_KIND_GAMEPAD  = 2,
    BT_KIND_KEYBOARD = 3,
    BT_KIND_MOUSE    = 4
};

u8 ClassifyBtDeviceKind(u32 classOfDevice);
const char* BtDeviceKindName(u8 kind);

struct SavedBtDevice {
    char macStr[18];
    char name[64];
    u32 classOfDevice;
    u8  kind;           // BtDeviceKind
    bool hasLinkKey;
    u8 linkKey[16];
};

struct AnyLinkConfig {
    u8 audioVolume;
    bool audioMuted;
    u8 micVolume;
    bool micEnabled;
    bool micMuted;
    u8 audioProfileMode; // 0 = A2DP Estereo (48 kHz Juego), 1 = HFP/SCO Voz + Mic (8 kHz Chat)
    u8 audioOutputMode;  // 0 = Auto/Both, 1 = Solo BT, 2 = Solo USB, 3 = Off
    // Calidad de audio BT: 0 = ruta validada (SBC joint, bp38, buffers
    // holgados), 1 = HQ experimental (bitpool dinamico 45/53).
    u8 audioQuality;
    // 0 = prioridad calidad (buffers ~32-43 ms), 1 = baja latencia (~21 ms).
    u8 audioLowLatency;
    u8 usbVolume;
    bool usbMuted;
    bool usbAudioEnabled;
    u8 usbChannelMode; // 0 Auto, 1 Stereo, 2 3.1, 3 4.1, 4 5.1, 5 7.1
    bool autoReconnect;
    // Guard de arranque: retiene HCI/reconexion Bluetooth hasta pasar el logo
    // de Xbox y asentar el sistema. Evita cuelgues si los auriculares ya estan
    // encendidos antes de arrancar la consola.
    bool btBootGuard;
    u8   btBootGuardSec;   // segundos de espera desde la carga del plugin (8..60)
    // USB Ethernet interno (Fase E2, solo kernel 17559; apagado por defecto).
    bool usbEthEnabled;
    // Override de timeout por comando HCI (0 = automatico por opcode/quirk; 100..10000 ms).
    u16  btHciCmdTimeoutMs;
    // Audio Bluetooth (A2DP). OFF por defecto en ABadAvatar/XeUnshackle (el
    // audio BT sobrecarga la memoria y crashea); el usuario puede activarlo con
    // bt_audio_enabled=1 para probar en esa variante.
    bool btAudioEnabled;
    // Audio por el jack de 3.5 mm de mandos DualShock 4 / DualSense por USB
    // (experimental, protocolo propietario HID). OFF por defecto; activar con
    // ds4_audio_enabled=1 y probar (emite un tono de 440 Hz como prueba).
    bool ds4AudioEnabled;
    // Fallback avanzado de arranque en frio: reset de puertos OHCI con un
    // dispositivo conectado pero deshabilitado. Desactivado por seguridad
    // para no tocar Wi-Fi/almacenamiento/otros USB.
    bool btOhciRescan;
    // Ultimo puerto OHCI donde se vio el dongle BT (0xFF = desconocido).
    // En arranque en frio se resetea SOLO ese puerto, nunca Wi-Fi/almacenamiento.
    u8 btLastCtrl;
    u8 btLastPort;
    // BLE/HOGP (Xbox One S / Series X|S). Activo por defecto; se puede
    // desactivar con bt_ble_enabled=0 si el dongle no soporta LE.
    bool btBleEnabled;
    // Controles y perifericos
    bool hidEnabled;       // capturar mandos HID USB
    bool hidGeneric;       // aceptar HID desconocido (experimental)
    bool hidKeyboardMouse; // reclamar teclado/raton HID (avanzado)
    bool hidInject;        // inyectar mando virtual XInput
    // Compatibilidad con Stealth Servers: no encadenar sobre hooks ajenos
    // (Proto, etc.). Desactivarlo solo para diagnostico avanzado.
    bool xinputSafeHooks;
    // En BadUpdate/XeUnshackle el trampolin de kernel XInputdReadState puede
    // congelar la consola. Con esto en false se usa solo la ruta XAM
    // (XamInputGetState), manteniendo audio y mandos.
    bool xinputKernelHooks;
    // Modo seguro para ABadAvatar/XeUnshackle: no instala trampolines de
    // kernel (XInput/Guide/Overlay) ni captura MEC. Deja USB/BT/HID y el
    // microfono, pero desactiva el enrutado de audio del juego.
    bool safeMode;
    // Modo cloud gaming (GodStix/NexusPlay): no inicializa AmpJack en este
    // arranque; requiere reinicio para aplicar y para volver al modo normal.
    bool cloudGamingMode;
    bool guideQuickPanel;  // mini-panel rapido en el menu Guia (guide_quick_panel)
    u8 language;           // 0 EN, 1 ES, 2 PT, 3 FR, 4 RU, 5 PL, 6 DE
    u8 uiTheme;            // 0 verde, 1 azul, 2 rojo, 3 naranja, 4 morado
    // Interfaz del Manager: modo simple por defecto; el avanzado muestra
    // diagnostico y opciones tecnicas.
    bool managerAdvanced;
    // Vibracion: 0..100 % aplicado a los motores de todos los mandos (0 = silencio).
    u8 vibrationScale;
    // Gatillos de impulso (Xbox One/Series por GIP): true = activados.
    bool impulseTriggers;
    // Diagnostico verboso ([RAZER-DIAG], [FLYDIGI-DIAG], [WLS-DIAG], [TITLE-BEFORE/AFTER]).
    // Apagado por defecto (0) para no llenar el log; activar con diag_verbose=1 en config.ini.
    bool diagVerbose;
    char lastDeviceAddress[18]; // "AA:BB:CC:DD:EE:FF"
    int savedDeviceCount;
    SavedBtDevice savedDevices[kMaxSavedBtDevices];
};

bool ParseBtMacString(const char* macStr, u8 outBdAddr[6]);

// Detecta y monta dinámicamente (solo si no existe el enlace simbólico) la unidad de almacenamiento:
// Orden: unidad de carga del plugin -> Hdd: -> Usb0: -> Usb1: -> IntMu:
// CERO escrituras en \Device\Flash (NAND). Crea <Unidad>:\Apps\AnyLink 360 solo si no existe.
bool ResolveAppsConfigDir(void* pluginModuleHandle, char* outDir, int outDirSize);
// Ruta completa del XEX que cargo el plugin (ANSI, sin normalizar). La usa el
// IPC de actualizacion para que el Manager sepa que archivo reemplazar.
bool ExtractPluginLoadPath(void* pluginModuleHandle, char* outPath, int outPathSize);

// Helpers de protección anti-bootloop (Capa 4 Fail-Safe: boot.lock)
bool BootLockExists(const char* appsDir);
bool CreateBootLock(const char* appsDir);
void RemoveBootLock(const char* appsDir);

bool LoadAnyLinkConfig(const char* appsDir, AnyLinkConfig& outConfig);
bool SaveAnyLinkConfig(const char* appsDir, const AnyLinkConfig& config);
void ResetDefaultConfig(AnyLinkConfig& outConfig);

// Accesos en caliente (hilo pasivo) a los ajustes de vibracion/impulso, usados por
// Xv_Tick() y por el motor de rumble de AmpJack.
void Config_SetVibrationScale(u8 percent);
u8   Config_GetVibrationScale();
void Config_SetImpulseTriggers(bool enabled);
bool Config_GetImpulseTriggers();
void Config_SetCloudGamingMode(bool enabled);
bool Config_GetCloudGamingMode();
// Control en caliente de volumen/mute del microfono (BT y USB). Devuelve 0..100.
void Config_SetMicControl(u8 volumePercent, bool enabled, bool muted);
u8   Config_GetMicGainPercent();
// Flag de diagnostico verboso (diag_verbose=1 en config.ini; por defecto 0).
void Config_SetDiagVerbose(bool enabled);
bool Config_GetDiagVerbose();
#ifdef __cplusplus
extern "C" int AnyLink_IsDiagVerbose(void);
#else
int AnyLink_IsDiagVerbose(void);
#endif
