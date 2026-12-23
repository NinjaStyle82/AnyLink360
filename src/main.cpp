#include "anylink_time.h"

#if defined(_XBOX)
#include <xtl.h>
#else
#include <stdint.h>
#endif

#include <stdio.h>
#include <string.h>
#include "anylink_ipc.h"
#include "build_id.h"
#include "logger.h"
#include "lang.h"
#include "remap.h"
#include "usb_bt_driver.h"
#include "config_store.h"
#include "config_save_policy.h"
#include "bt_audio_reconnect_policy.h"
#include "cloud_compat_policy.h"
#include "compat.h"
#include "audio_capture.h"
#include "audio_pipeline.h"
#include "bt_hid.h"
#include "ble_hogp.h"
#include "bt_stack.h"
#include "usb_audio.h"
#include "usb_hid.h"
#include "xinput_virtual.h"
#include "kbm_map.h"
#include "guide_panel.h"
#include "xbox_hooks.h"
#include "title_gate.h"
#include "ampjack_bridge.h"
#include "voice_sync.h"
#include "usb_enet.h"

#ifdef _XBOX
typedef LONG NTSTATUS;
#define STATUS_SUCCESS ((NTSTATUS)0x00000000L)

typedef struct _ANSI_STRING_NT {
    USHORT Length;
    USHORT MaximumLength;
    PCHAR  Buffer;
} ANSI_STRING_NT, *PANSI_STRING_NT;

typedef struct _OBJECT_ATTRIBUTES_NT {
    HANDLE RootDirectory;
    PANSI_STRING_NT ObjectName;
    ULONG Attributes;
} OBJECT_ATTRIBUTES_NT, *POBJECT_ATTRIBUTES_NT;

typedef struct _IO_STATUS_BLOCK_NT {
    union {
        NTSTATUS Status;
        PVOID Pointer;
    };
    ULONG_PTR Information;
} IO_STATUS_BLOCK_NT, *PIO_STATUS_BLOCK_NT;

typedef DWORD (*XamInputGetState_t)(DWORD dwUserIndex, DWORD dwFlags, XINPUT_STATE* pState);

extern "C" {
    VOID __cdecl XapiThreadStartup(VOID (__cdecl *StartRoutine)(VOID*), VOID* StartContext);

    DWORD __stdcall ExCreateThread(
        PHANDLE pHandle,
        DWORD dwStackSize,
        LPDWORD lpThreadId,
        PVOID apiThreadStartup,
        LPTHREAD_START_ROUTINE lpStartAddress,
        LPVOID lpParameter,
        DWORD dwCreationFlagsMod
    );

    NTSTATUS __stdcall NtCreateFile(
        PHANDLE FileHandle,
        ACCESS_MASK DesiredAccess,
        POBJECT_ATTRIBUTES_NT ObjectAttributes,
        PIO_STATUS_BLOCK_NT IoStatusBlock,
        PLARGE_INTEGER AllocationSize,
        ULONG FileAttributes,
        ULONG ShareAccess,
        ULONG CreateDisposition,
        ULONG CreateOptions
    );
    NTSTATUS __stdcall NtWriteFile(
        HANDLE FileHandle,
        HANDLE Event,
        PVOID ApcRoutine,
        PVOID ApcContext,
        PIO_STATUS_BLOCK_NT IoStatusBlock,
        PVOID Buffer,
        ULONG Length,
        PLARGE_INTEGER ByteOffset
    );
    NTSTATUS __stdcall NtClose(HANDLE Handle);
}

// PRUEBA DE VIDA INMEDIATA (LÃ­nea 1 de MainThread):
// Usa directamente NtCreateFile + NtWriteFile + NtClose de xboxkrnl.exe SIN CRT ni ObCreateSymbolicLink.
static bool WriteAliveProofOnDevice(const char* deviceRoot) {
    if (!deviceRoot || !deviceRoot[0]) return false;
    char pathBuf[160];
    _snprintf(pathBuf, sizeof(pathBuf) - 1, "%s\\AnyLink360_alive.txt", deviceRoot);
    pathBuf[sizeof(pathBuf) - 1] = '\0';
    __try {
        ANSI_STRING_NT objName;
        objName.Length = static_cast<USHORT>(strlen(pathBuf));
        objName.MaximumLength = static_cast<USHORT>(objName.Length + 1);
        objName.Buffer = pathBuf;

        OBJECT_ATTRIBUTES_NT objAttr;
        objAttr.RootDirectory = NULL;
        objAttr.ObjectName = &objName;
        objAttr.Attributes = 0x40; // OBJ_CASE_INSENSITIVE

        IO_STATUS_BLOCK_NT ioStatus;
        memset(&ioStatus, 0, sizeof(ioStatus));

        HANDLE hFile = NULL;
        // FILE_OVERWRITE_IF = 5, FILE_SYNCHRONOUS_IO_NONALERT = 0x20
        NTSTATUS st = NtCreateFile(
            &hFile,
            GENERIC_WRITE | SYNCHRONIZE,
            &objAttr,
            &ioStatus,
            NULL,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ,
            5,
            0x20
        );
        if (st == STATUS_SUCCESS && hFile != NULL) {
            const char msg[] = "MainThread iniciado\r\n";
            LARGE_INTEGER offset;
            offset.QuadPart = 0;
            NtWriteFile(
                hFile,
                NULL,
                NULL,
                NULL,
                &ioStatus,
                const_cast<char*>(msg),
                static_cast<ULONG>(sizeof(msg) - 1),
                &offset
            );
            NtClose(hFile);
            return true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        // Nunca propagar una excepciÃ³n desde la prueba de vida
    }
    return false;
}

static void WriteAliveProofRaw(void* pluginModuleHandle) {
    const char* activeRoot = NULL;
    char loadPath[260];
    if (ExtractPluginLoadPath(pluginModuleHandle, loadPath, sizeof(loadPath))) {
        if (strstr(loadPath, "Mass3")) activeRoot = "\\Device\\Mass3";
        else if (strstr(loadPath, "Mass2")) activeRoot = "\\Device\\Mass2";
        else if (strstr(loadPath, "Mass1")) activeRoot = "\\Device\\Mass1";
        else if (strstr(loadPath, "Mass0")) activeRoot = "\\Device\\Mass0";
        else if (strstr(loadPath, "Harddisk0")) activeRoot = "\\Device\\Harddisk0\\Partition1";
        else if (strstr(loadPath, "BuiltInMuMmc")) activeRoot = "\\Device\\BuiltInMuMmcStorage";
        else if (strstr(loadPath, "BuiltInMuSfc")) activeRoot = "\\Device\\BuiltInMuSfc";
    }
    static const char* const kRoots[] = {
        "\\Device\\Harddisk0\\Partition1",
        "\\Device\\Mass0",
        "\\Device\\Mass1",
        "\\Device\\Mass2",
        "\\Device\\Mass3",
        "\\Device\\BuiltInMuSfc",
        "\\Device\\BuiltInMuMmcStorage"
    };
    if (activeRoot && WriteAliveProofOnDevice(activeRoot)) return;
    for (unsigned int i = 0; i < sizeof(kRoots) / sizeof(kRoots[0]); ++i) {
        if (activeRoot && strcmp(activeRoot, kRoots[i]) == 0) continue;
        if (WriteAliveProofOnDevice(kRoots[i])) return;
    }
}
#endif

namespace {

volatile bool   g_running = true;
volatile LONG   g_shuttingDown = 0;
volatile LONG   g_ipcReady = 0;
volatile LONG   g_saveConfigRequested = 0;
volatile LONG   g_cfgSaveLastChangeMs = 0;
volatile LONG   g_saveRemapRequested = 0;
volatile LONG   g_manualAudioDisconnect = 0;
volatile LONG   g_autoConnectReset = 0;
volatile LONG   g_mecResumeAtTick = 0;
static u8       g_uiTheme = 0;
char            g_appsDir[260] = "";
HANDLE          g_pluginModule = NULL;

#if defined(ANYLINK_PEERPRESSURE) && ANYLINK_PEERPRESSURE
static const unsigned long kBuildVariantId = ANYLINK_BUILD_VARIANT_PEERPRESSURE;
static const char kBuildVariantMarker[] = "ANYLINK_BUILD_VARIANT=PEERPRESSURE";
static const char kBuildVariantName[] = "PeerPressure/pploader";
#elif defined(ANYLINK_INCLUDE_USBDSEC) && ANYLINK_INCLUDE_USBDSEC
static const unsigned long kBuildVariantId = ANYLINK_BUILD_VARIANT_RGH;
static const char kBuildVariantMarker[] = "ANYLINK_BUILD_VARIANT=RGH";
static const char kBuildVariantName[] = "RGH/JTAG";
#else
static const unsigned long kBuildVariantId = ANYLINK_BUILD_VARIANT_XE;
static const char kBuildVariantMarker[] = "ANYLINK_BUILD_VARIANT=XEUNSHACKLE";
static const char kBuildVariantName[] = "XeUnshackle/ABadAvatar";
#endif
static const char kReleaseMarker[] = "ANYLINK_RELEASE_VERSION=" ANYLINK_RELEASE_VERSION_TEXT;
static const char kBuildIdMarker[] = "ANYLINK_BUILD_ID=" ANYLINK_BUILD_ID;

UsbBtDriver*            g_btDriverPtr     = NULL;
AudioCapture*           g_audioCapturePtr = NULL;
LowLatencyAudioPipeline* g_pipelinePtr    = NULL;

CRITICAL_SECTION g_cfgLock;
bool             g_cfgLockInit = false;
AnyLinkConfig    g_cfg;

// Emulacion por titulo (exceptions.ini / seen_titles.txt).
CRITICAL_SECTION g_titleLock;
bool             g_titleLockInit = false;
volatile LONG    g_currentTitleId = 0;
typedef unsigned int (*XamGetCurrentTitleId_t)();
XamGetCurrentTitleId_t g_pfnGetTitleId = NULL;

// Instancias estaticas (nunca en pila de RunAnyLinkMain) para que SafeShutdown()
// y llamadas IPC no referencien memoria de pila liberada tras una excepcion SEH.
static AudioCapture s_audioCapture;
static UsbBtDriver  s_btDriver;
static volatile LONG g_safeModeActive = 0;
static volatile LONG g_cloudGamingModeActive = 0;

void SafeShutdown(const char* moduleName, u32 exceptionCode, void* exceptionAddr) {
    g_running = false;
    InterlockedExchange(&g_shuttingDown, 1);
    InterlockedExchange(&g_ipcReady, 0);

    if (g_audioCapturePtr) {
        g_audioCapturePtr->Shutdown();
        g_audioCapturePtr = NULL;
    }
    GuidePanel_Shutdown();
    Xv_Shutdown();
    UsbAudio_Shutdown();
    UsbEnet_Shutdown();
    if (g_btDriverPtr) {
        g_btDriverPtr->Shutdown();
        g_btDriverPtr = NULL;
    }
    AmpJack_Shutdown();
    XInputCaps_RestorePatch();
    UsbdSec_RestorePatch();
    g_pipelinePtr = NULL;

    if (g_appsDir[0] != '\0') {
        RemoveBootLock(g_appsDir);
    }

    LogError("SafeShutdown activado en [%s] | Codigo: 0x%08X | Dir: 0x%08X",
             moduleName ? moduleName : "AnyLink360",
             static_cast<unsigned>(exceptionCode),
             reinterpret_cast<unsigned>(exceptionAddr));

    ShowConsoleNotification(LT(LT_ERR_PROTECTED));
}

static void FormatBtMacUpper(const u8 bdAddr[6], char outMac[18]) {
    _snprintf(outMac, 18, "%02X:%02X:%02X:%02X:%02X:%02X",
              static_cast<unsigned>(bdAddr[5]),
              static_cast<unsigned>(bdAddr[4]),
              static_cast<unsigned>(bdAddr[3]),
              static_cast<unsigned>(bdAddr[2]),
              static_cast<unsigned>(bdAddr[1]),
              static_cast<unsigned>(bdAddr[0]));
    outMac[17] = '\0';
}

static bool UpsertSavedDeviceLocked(
    const char* macStr,
    const char* name,
    u32 cod,
    const u8* optionalLinkKey
) {
    if (!macStr || macStr[0] == '\0') return false;
    u8 tmpMac[6];
    if (!ParseBtMacString(macStr, tmpMac)) return false;

    int foundIdx = -1;
    for (int i = 0; i < g_cfg.savedDeviceCount; ++i) {
        if (_stricmp(g_cfg.savedDevices[i].macStr, macStr) == 0) {
            foundIdx = i;
            break;
        }
    }

    const bool existed = (foundIdx >= 0);
    bool changed = !existed;
    if (!existed) {
        if (g_cfg.savedDeviceCount < kMaxSavedBtDevices) {
            foundIdx = g_cfg.savedDeviceCount++;
        } else {
            foundIdx = kMaxSavedBtDevices - 1;
        }
        memset(&g_cfg.savedDevices[foundIdx], 0, sizeof(g_cfg.savedDevices[foundIdx]));
    }

    SavedBtDevice& entry = g_cfg.savedDevices[foundIdx];
    char normMac[sizeof(entry.macStr)];
    _snprintf(normMac, sizeof(normMac), "%s", macStr);
    normMac[sizeof(normMac) - 1] = '\0';
    if (strcmp(entry.macStr, normMac) != 0) {
        memcpy(entry.macStr, normMac, sizeof(entry.macStr));
        changed = true;
    }

    if (name && name[0] != '\0') {
        char normName[sizeof(entry.name)];
        _snprintf(normName, sizeof(normName), "%s", name);
        normName[sizeof(normName) - 1] = '\0';
        if (strcmp(entry.name, normName) != 0) {
            memcpy(entry.name, normName, sizeof(entry.name));
            changed = true;
        }
    } else if (entry.name[0] == '\0') {
        _snprintf(entry.name, sizeof(entry.name), "%s", normMac);
        entry.name[sizeof(entry.name) - 1] = '\0';
        changed = true;
    }

    if (cod != 0u) {
        if (entry.classOfDevice != cod) {
            entry.classOfDevice = cod;
            changed = true;
        }
        const u8 kind = ClassifyBtDeviceKind(cod);
        if (kind != BT_KIND_UNKNOWN && entry.kind != kind) {
            entry.kind = kind;
            changed = true;
        }
    } else if (!existed && entry.classOfDevice == 0u) {
        entry.classOfDevice = 0x240404u;
        if (entry.kind == BT_KIND_UNKNOWN) {
            entry.kind = BT_KIND_AUDIO;
        }
        changed = true;
    }

    if (optionalLinkKey != NULL) {
        if (!entry.hasLinkKey || memcmp(entry.linkKey, optionalLinkKey, 16) != 0) {
            memcpy(entry.linkKey, optionalLinkKey, 16);
            entry.hasLinkKey = true;
            changed = true;
        }
    }

    if (foundIdx > 0) {
        SavedBtDevice chosen = g_cfg.savedDevices[foundIdx];
        for (int k = foundIdx; k > 0; --k) {
            g_cfg.savedDevices[k] = g_cfg.savedDevices[k - 1];
        }
        g_cfg.savedDevices[0] = chosen;
        changed = true;
    }
    return changed;
}

#ifdef _XBOX
static bool IsSafeModeButtonComboHeld() {
    XamInputGetState_t pfnInput = reinterpret_cast<XamInputGetState_t>(
        ResolveModuleExport("xam.xex", 401)
    );
    if (!pfnInput) {
        return false;
    }
    for (DWORD i = 0; i < 4; ++i) {
        XINPUT_STATE st;
        memset(&st, 0, sizeof(st));
        if (pfnInput(i, 0, &st) == ERROR_SUCCESS) {
            const WORD combo = XINPUT_GAMEPAD_LEFT_SHOULDER | XINPUT_GAMEPAD_RIGHT_SHOULDER;
            if ((st.Gamepad.wButtons & combo) == combo) {
                return true;
            }
        }
    }
    return false;
}

// Consulta el Title ID actual (cada ~1 s) y aplica la lista de excepciones.
// El plugin se carga en cada titulo, pero algunos titulos cambian de ID en
// caliente (content packages); por eso se sondea en vez de asumir solo el
// arranque.
static void UpdateTitleGate() {
    static DWORD s_nextMs = 0;
    static unsigned int s_lastId = 0;
    const DWORD now = AnyLink_NowMs();
    if (s_nextMs != 0 && (now - s_nextMs) < 1000u) return;
    s_nextMs = now;

    unsigned int titleId = 0;
    if (g_pfnGetTitleId) {
        __try {
            titleId = g_pfnGetTitleId();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            titleId = 0;
        }
    }
    if (titleId == 0u || titleId == s_lastId) return;
    const unsigned int prevTitleId = s_lastId;
    s_lastId = titleId;
    InterlockedExchange(&g_currentTitleId, static_cast<LONG>(titleId));
    AmpJack_LogTitleTransition(prevTitleId, titleId);

    bool excluded = false;
    bool isNew = false;
    if (g_titleLockInit) {
        EnterCriticalSection(&g_titleLock);
        // Recargar siempre: si el plugin es residente entre titulos, el Manager
        // pudo cambiar exceptions.ini mientras el juego no estaba activo.
        TitleGate_Load();
        isNew = TitleGate_MarkSeen(titleId);
        excluded = TitleGate_IsExcluded(titleId);
        if (isNew) TitleGate_SaveSeen();
        LeaveCriticalSection(&g_titleLock);
    }
    // No tocar el dongle BT mientras el titulo nuevo esta arrancando. Sin esto,
    // el HCI_Reset podia quedarse sin respuesta y congelar el splash de Aurora.
    if (g_btDriverPtr) {
        g_btDriverPtr->PauseForTitleChange(12000u);
    }
    Xv_SetTitleEmulationAllowed(!excluded);
    Xv_SetXbox1ModeEnabled(titleId == 0xFFFE07D2u);
    Kbm_OnTitleChanged(titleId);
    Xv_OnTitleChanged();
    {
        static bool s_cloudCompat = false;
        static bool s_guideBeforeCloud = false;
        const bool cloud = CloudCompat_NextActive(s_cloudCompat, titleId);
        if (cloud != s_cloudCompat) {
            if (cloud) {
                s_guideBeforeCloud = GuidePanel_IsEnabled();
                GuidePanel_SetEnabled(false);
                AmpJack_SetCloudCompatibility(true);
                LogInfo("[CLOUD] Sesion GodStix/NexusPlay detectada: overlay/Guia/voz/MEC pausados; Ethernet/BT/HID/mandos activos.");
            } else {
                GuidePanel_SetEnabled(s_guideBeforeCloud);
                AmpJack_SetCloudCompatibility(false);
                LogInfo("[CLOUD] Saliendo de sesion GodStix/NexusPlay: overlay/Guia/voz/MEC reanudados.");
            }
            s_cloudCompat = cloud;
        }
    }
    LogInfo("[TITLE] 0x%08X (nuevo=%d). Emulacion de mando: %s.",
            titleId, isNew ? 1 : 0, excluded ? "OFF (excepcion)" : "ON");
}

static void RunAnyLinkMain(void* pluginModuleHandle) {
    g_pluginModule = pluginModuleHandle;
    // 1. DetecciÃ³n temprana de unidad. En consolas solo-USB o ABadAvatar el
    // almacenamiento puede tardar varios segundos en enumerarse (DashLaunch
    // carga muy temprano). Si aÃºn no estÃ¡ listo tras 10 s, NO abortamos:
    // iniciamos los drivers con valores por defecto y reintentamos en 2Âº plano.
    bool hasStorage = false;
    for (int stAttempt = 0; stAttempt < 50 && g_running; ++stAttempt) {
        if (ResolveAppsConfigDir(pluginModuleHandle, g_appsDir, sizeof(g_appsDir))) {
            hasStorage = true;
            break;
        }
        if ((stAttempt % 10) == 9) {
            LogInfo("[STORAGE] Esperando almacenamiento (intento %d/50)...", stAttempt + 1);
        }
        Sleep(200);
    }
    if (!g_running) {
        return;
    }
    if (hasStorage) {
        char logPath[260];
        _snprintf(logPath, sizeof(logPath), "%s\\AnyLink360.log", g_appsDir);
        LogInit(logPath);
        LogInfo("AnyLink360 daemon iniciado (modo headless IPC, sin hooks XUI) v%s [%s] build=%s [%s] [%s] [%s]. Carpeta: %s",
                ANYLINK_RELEASE_VERSION_STR,
                kBuildVariantName,
                ANYLINK_BUILD_ID,
                kBuildVariantMarker,
                kReleaseMarker,
                kBuildIdMarker,
                g_appsDir);
    } else {
        g_appsDir[0] = '\0';
        LogError("[STORAGE] Unidad aun no montada tras 10 s; iniciando con valores por defecto y reintentando.");
    }

    // Cargar configuracion e idioma antes de cualquier aviso (incluido modo
    // seguro), para que las notificaciones usen el idioma elegido en el Manager.
    InitializeCriticalSection(&g_cfgLock);
    g_cfgLockInit = true;
    EnterCriticalSection(&g_cfgLock);
    LoadAnyLinkConfig(g_appsDir, g_cfg);
    AnyLinkConfig initCfg = g_cfg;
    LeaveCriticalSection(&g_cfgLock);
    Config_SetVibrationScale(initCfg.vibrationScale);
    Config_SetImpulseTriggers(initCfg.impulseTriggers);
    Config_SetMicControl(initCfg.micVolume, initCfg.micEnabled, initCfg.micMuted);
    Config_SetDiagVerbose(initCfg.diagVerbose);
    Config_SetCloudGamingMode(initCfg.cloudGamingMode);
    Lang_Set(initCfg.language);
    g_uiTheme = initCfg.uiTheme;
    Kbm_Init(g_appsDir);

    // Emulacion por titulo: cargar excepciones y titulos vistos. El gate se
    // consulta periodicamente en el bucle; por defecto la emulacion esta ON.
    InitializeCriticalSection(&g_titleLock);
    g_titleLockInit = true;
    EnterCriticalSection(&g_titleLock);
    TitleGate_SetAppsDir(g_appsDir);
    if (hasStorage) {
        TitleGate_Load();
        TitleGate_LoadSeen();
    }
    LeaveCriticalSection(&g_titleLock);
    g_pfnGetTitleId = reinterpret_cast<XamGetCurrentTitleId_t>(
        ResolveModuleExport("xam.xex", 0x1CFu)); // XamGetCurrentTitleId

    // Deteccion de conflictos (UsbdSecPatch / BT360 / drivers HID ajenos).
    Compat_SetActiveDir(g_appsDir);
    Compat_Scan();
    Compat_NotifyOnce();
    if (Compat_IsModuleLoaded("hidmouse.xex")) {
        HidUsb_SetPreserveNativeMouse(true);
        LogInfo("[COMPAT] hidmouse.xex cargado: raton/teclado HID nativos preservados para 240p Dream.");
    }

    // 2. ProtecciÃ³n anti-bootloop (boot.lock o combo LB + RB)
    const bool bootLockPresent = hasStorage && BootLockExists(g_appsDir);
    const bool safeComboHeld = IsSafeModeButtonComboHeld();
    if (bootLockPresent || safeComboHeld) {
        if (bootLockPresent) RemoveBootLock(g_appsDir);
        const bool lockOnly = bootLockPresent && !safeComboHeld;
        if (lockOnly) {
            LogError("Modo seguro activado solo por boot.lock residual; boot.lock eliminado al instante. "
                     "Reinicia para volver a la normalidad (driver USB/FTP omitidos en este arranque).");
            ShowConsoleNotification(LT(LT_SAFE_MODE_AUTO));
        } else {
            LogError("Modo seguro activado (boot.lock previo o LB+RB). Driver USB y captura omitidos.");
            ShowConsoleNotification(LT(LT_SAFE_MODE));
        }
        InterlockedExchange(&g_ipcReady, 1);
        while (g_running && InterlockedCompareExchange(&g_shuttingDown, 0, 0) == 0) {
            if (g_appsDir[0] == '\0' &&
                ResolveAppsConfigDir(pluginModuleHandle, g_appsDir, sizeof(g_appsDir))) {
                char lp[260];
                _snprintf(lp, sizeof(lp), "%s\\AnyLink360.log", g_appsDir);
                LogInit(lp);
            }
            const DWORD safeNow = AnyLink_NowMs();
            const bool newSaveRequest = InterlockedExchange(&g_saveConfigRequested, 0) != 0;
            uint32_t lastChange = static_cast<uint32_t>(
                InterlockedCompareExchange(&g_cfgSaveLastChangeMs, 0, 0));
            if (ConfigSaveDebouncePolicy::Observe(newSaveRequest, static_cast<uint32_t>(safeNow), lastChange)) {
                InterlockedExchange(&g_cfgSaveLastChangeMs, static_cast<LONG>(lastChange));
            }
            if (g_cfgLockInit && g_appsDir[0] != '\0' &&
                ConfigSaveDebouncePolicy::Due(false, lastChange, static_cast<uint32_t>(safeNow))) {
                InterlockedExchange(&g_cfgSaveLastChangeMs, 0);
                EnterCriticalSection(&g_cfgLock);
                AnyLinkConfig snap = g_cfg;
                LeaveCriticalSection(&g_cfgLock);
                SaveAnyLinkConfig(g_appsDir, snap);
            }
            Sleep(100);
        }
        InterlockedExchange(&g_ipcReady, 0);
        return;
    }

    bool bootLockActive = false;
    if (hasStorage) {
        bootLockActive = CreateBootLock(g_appsDir);
    }

    // UsbdSecPatch condicional: en XeUnshackle ya esta y no se toca; en
    // RGH/JTAG sin parche se aplica aqui. NUNCA en modo seguro (safe_mode=1),
    // que es el escape hatch para consolas con cuelgues de kernel/E71.
    if (!initCfg.safeMode && !initCfg.cloudGamingMode) {
        if (UsbdSec_EnsurePatch()) {
            Compat_SetUsbdSecPatchActive(true);
        }
        // XInputCapsPatch (dispew): mandos XInput de clase 2 reportan GAMEPAD
        // en vez de Unknown (arregla sticks/triggers en Aurora y rechazos de
        // apps). Solo build 17559 y con verificacion de opcode (fail-closed).
        XInputCaps_EnsurePatch();
    } else {
        LogInfo("[USBD] safe_mode activo: parches de kernel omitidos (UsbdSecPatch/XInputCaps).");
    }

    // Si el plugin arranca dentro de Aurora, esperar a que termine el splash
    // antes de tocar USB/BT/XAM. Sin esto, el HCI_Reset podia no responder y
    // congelar la consola en "Bienvenido a Aurora".
    unsigned int startTitleId = 0u;
    if (g_pfnGetTitleId) {
        __try {
            startTitleId = g_pfnGetTitleId();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            startTitleId = 0u;
        }
    }
    const bool startInAurora = (startTitleId == 0xF5D10000u);
    if (startInAurora) {
        LogInfo("[TITLE] Aurora detectado al arrancar (0x%08X); init USB/BT retrasado 15 s (splash).",
                startTitleId);
    }

    // Remapeo persistido.
    Remap_Init();
    if (hasStorage) {
        Remap_Load(g_appsDir);
    }

    InterlockedExchange(&g_safeModeActive, initCfg.safeMode ? 1 : 0);
    InterlockedExchange(&g_cloudGamingModeActive, initCfg.cloudGamingMode ? 1 : 0);
    g_pipelinePtr = NULL;

    AudioCapture& audioCapture = s_audioCapture;
    g_audioCapturePtr = &audioCapture;
    audioCapture.SetVolumeAndMute(initCfg.audioVolume, initCfg.audioMuted);

    UsbBtDriver& btDriver = s_btDriver;
    g_btDriverPtr = &btDriver;
    if (startInAurora) {
        // El worker no toca el dongle hasta que Aurora termina de arrancar.
        btDriver.PauseForTitleChange(15000u);
    }
    btDriver.BindAudioCapture(&audioCapture);
    btDriver.SetAppsDir(g_appsDir);
    HidUsb_BindAudioCapture(&audioCapture);
    BtHid_SetAudioCapture(&audioCapture);
    // Por defecto desactivado: no se resetean puertos OHCI ajenos.
    btDriver.SetOhciRescanEnabled(initCfg.btOhciRescan);
    btDriver.SetBleEnabled(initCfg.btBleEnabled);
    btDriver.SetAudioQuality(initCfg.audioQuality);
    btDriver.SetAudioLowLatency(initCfg.audioLowLatency != 0u);
    btDriver.SetColdPort(initCfg.btLastCtrl, initCfg.btLastPort);
    // Seguridad de arranque: no tocar HCI/USB hasta que pase el logo de Xbox.
    btDriver.SetBootGuard(initCfg.btBootGuard, initCfg.btBootGuardSec);
    btDriver.SetHciCommandTimeoutMs(initCfg.btHciCmdTimeoutMs);

    // La captura HID se configura ANTES de registrar el driver USBD: asi un
    // dispositivo presente en el arranque nunca se reclama si esta desactivada.
    HidUsb_SetEnabled(initCfg.hidEnabled);
    HidUsb_SetGenericMode(initCfg.hidGeneric);
    {
        const bool kbmOn = initCfg.hidKeyboardMouse || Kbm_IsEnabled();
        HidUsb_SetKeyboardMouse(kbmOn);
        if (kbmOn && !Kbm_IsEnabled()) Kbm_SetEnabled(true);
    }
    HidUsb_SetDs4AudioEnabled(initCfg.ds4AudioEnabled);
    BtHid_SetDs4AudioEnabled(initCfg.ds4AudioEnabled);
    UsbAudio_SetDualSenseAudioEnabled(initCfg.ds4AudioEnabled);

    // Armar el Match Ethernet antes de registrar USBD. El worker instala
    // los hooks NIC y arranca el motor despues de la ventana de arranque.
    UsbEnet_Initialize(initCfg.usbEthEnabled);

    // 2b. Inicializar modulo AmpJack solo fuera de Modo Seguro (en Modo Seguro no
    // arrancan los hilos AmpJack y no debe reclamar dispositivos USB GIP/MT76).
    if (!initCfg.safeMode && !initCfg.cloudGamingMode) {
        AmpJack_Initialize(false);
    } else if (initCfg.cloudGamingMode) {
        LogInfo("[CLOUD-MODE] Modo cloud gaming activo: AmpJack y captura MEC omitidos en este arranque.");
    }

    // 3. Registrar driver USBD Bluetooth en kernel
    if (!btDriver.Initialize()) {
        LogError("No se pudo iniciar el driver USB Bluetooth en kernel (continuando sin bloqueo).");
    } else {
        // El despachador USBD de AnyLink ya esta registrado: habilitar el
        // rescaneo pasivo para un adaptador Ethernet presente desde el arranque.
        UsbEnet_NotifyUsbdRegistered();
    }
    btDriver.SetAudioProfileMode(initCfg.audioProfileMode);

    // Cargar link keys y metadatos de todos los dispositivos guardados para permitir
    // reconexiones ENTRANTES de auriculares y mandos BT al encenderse.
    if (initCfg.savedDeviceCount > 0) {
        for (int i = 0; i < initCfg.savedDeviceCount; ++i) {
            const SavedBtDevice& sd = initCfg.savedDevices[i];
            u8 addr[6];
            if (ParseBtMacString(sd.macStr, addr)) {
                btDriver.SetSavedDeviceMeta(addr, sd.name, sd.classOfDevice, sd.kind);
                if (sd.hasLinkKey) {
                    btDriver.SetStoredLinkKey(addr, sd.linkKey);
                    LogInfo("[BT] Link key cargada para conexion entrante de [%s] (%s).",
                            sd.macStr, sd.name);
                }
            }
        }
    }

    // Audio USB (UAC1/UAC2) integrado en el driver USBD del HCI. Sin CRT en
    // callbacks (logs diferidos) y con validacion de descriptores para evitar
    // cuelgues. Se respeta el ajuste guardado; por defecto esta activo.
    UsbAudio_SetEnabled(initCfg.usbAudioEnabled);
    UsbAudio_SetOutputMode(initCfg.audioOutputMode);
    UsbAudio_SetChannelMode(initCfg.usbChannelMode);
    UsbAudio_SetVolume(initCfg.usbVolume);
    UsbAudio_SetMute(initCfg.usbMuted);

    // HID (mandos/teclado/raton) y mando virtual XInput. Todo fail-closed:
    // si algo no valida, la consola sigue igual y solo se avisa por el log.
    // La captura HID se activa AQUI (despues del sondeo BT en frio), nunca
    // durante la enumeracion inicial del bus.
    HidUsb_SetEnabled(initCfg.hidEnabled);
    if (initCfg.safeMode || initCfg.cloudGamingMode) {
        LogInfo("[SAFE] Modo seguro activo: sin trampolines XInput/Guide/Overlay "
                "ni captura MEC. USB/BT/HID y microfono siguen activos.");
        Xv_SetEnabled(false);
        GuidePanel_SetEnabled(false);
    } else {
        Xv_SetSafeHooks(initCfg.xinputSafeHooks);
        // Ruta kernel + XamUserBindDeviceCallback SIEMPRE activa (como BT360):
        // es la unica forma de registrar el mando dentro de XAM y que Aurora y
        // los juegos lo vean. El modo seguro la omite (Xv_SetEnabled(false)).
        Xv_SetKernelHooks(initCfg.xinputKernelHooks);
        Xv_SetEnabled(initCfg.hidInject);
        Xv_Initialize();
        GuidePanel_Initialize();
        GuidePanel_SetEnabled(initCfg.guideQuickPanel);
    }

    if (!g_running) {
        GuidePanel_Shutdown();
        Xv_Shutdown();
        UsbAudio_Shutdown();
        UsbEnet_Shutdown();
        btDriver.Shutdown();
        AmpJack_Shutdown();
        XInputCaps_RestorePatch();
        UsbdSec_RestorePatch();
        if (g_appsDir[0] != '\0') RemoveBootLock(g_appsDir);
        g_btDriverPtr = NULL;
        g_audioCapturePtr = NULL;
        g_pipelinePtr = NULL;
        return;
    }

    // 4. Instalar captura PCM del sistema en kernel (sin tocar hud.xex ni XAM)
    if (initCfg.safeMode) {
        LogInfo("[SAFE] Captura MEC omitida (audio del juego por HDMI/AV intacto).");
    } else if (initCfg.cloudGamingMode) {
        LogInfo("[CLOUD-MODE] Captura MEC omitida (audio Bluetooth/DS4/AmpJack no disponible en este modo).");
    } else if (!audioCapture.Initialize()) {
        LogInfo("Captura de audio del sistema no instalada (audio HDMI/AV intacto).");
    }
    if (!initCfg.safeMode && !initCfg.cloudGamingMode) {
        AmpJack_StartHooksAndThreads();
    } else {
        // Modo seguro omite hooks de voz: cerrar la ventana de voz para que
        // BT-COLD/ENET-COLD no queden retenidos esperando voiceDone.
        AmpJack_NotifyVoiceHooksEnd();
    }

    InterlockedExchange(&g_ipcReady, 1);

    // Mantener boot.lock activo durante 15 s tras el arranque para que si un
    // hook o el bootanim se congela en el logo de Xbox, el proximo reinicio
    // entre automaticamente en Modo Seguro.
    const DWORD bootDoneTick = AnyLink_NowMs();
    DWORD nextStorageRetryTick = bootDoneTick + 2000u;
    LogInfo("Inicializacion headless completada sin errores. IPC v5.0 lista (AnyLink 360 v5.1).");
    ShowConsoleNotification(LT(initCfg.cloudGamingMode ? LT_CLOUD_MODE : LT_LOADED));

    // 5. Bucle ligero en segundo plano (100 ms): link keys, persistencia diferida y telemetrÃ­a
    while (g_running && InterlockedCompareExchange(&g_shuttingDown, 0, 0) == 0) {
        const DWORD loopNowTick = AnyLink_NowMs();
        if (bootLockActive && (loopNowTick - bootDoneTick) >= 15000u) {
            RemoveBootLock(g_appsDir);
            bootLockActive = false;
            LogInfo("[BOOT] Arranque estable verificado (15 s); boot.lock eliminado.");
        }
        if (g_appsDir[0] == '\0' && static_cast<LONG>(loopNowTick - nextStorageRetryTick) >= 0) {
            nextStorageRetryTick = loopNowTick + 2000u;
            if (ResolveAppsConfigDir(pluginModuleHandle, g_appsDir, sizeof(g_appsDir))) {
                char lateLogPath[260];
                _snprintf(lateLogPath, sizeof(lateLogPath), "%s\\AnyLink360.log", g_appsDir);
                LogInit(lateLogPath);
                LogInfo("[STORAGE] Unidad detectada tardiamente: %s", g_appsDir);
                btDriver.SetAppsDir(g_appsDir);
                Kbm_Init(g_appsDir);
                if (g_titleLockInit) {
                    EnterCriticalSection(&g_titleLock);
                    TitleGate_SetAppsDir(g_appsDir);
                    TitleGate_Load();
                    TitleGate_LoadSeen();
                    LeaveCriticalSection(&g_titleLock);
                }
                if (g_cfgLockInit) {
                    AnyLinkConfig lateSnap;
                    EnterCriticalSection(&g_cfgLock);
                    LoadAnyLinkConfig(g_appsDir, g_cfg);
                    lateSnap = g_cfg;
                    LeaveCriticalSection(&g_cfgLock);
                    Config_SetVibrationScale(lateSnap.vibrationScale);
    Config_SetImpulseTriggers(lateSnap.impulseTriggers);
    Config_SetMicControl(lateSnap.micVolume, lateSnap.micEnabled, lateSnap.micMuted);
    Config_SetCloudGamingMode(lateSnap.cloudGamingMode);
                    GuidePanel_SetEnabled(lateSnap.guideQuickPanel && !lateSnap.safeMode && !lateSnap.cloudGamingMode);
                    Lang_Set(lateSnap.language);
                    HidUsb_SetDs4AudioEnabled(lateSnap.ds4AudioEnabled);
                    BtHid_SetDs4AudioEnabled(lateSnap.ds4AudioEnabled);
                    UsbAudio_SetDualSenseAudioEnabled(lateSnap.ds4AudioEnabled);
                    btDriver.SetBleEnabled(lateSnap.btBleEnabled);
                    btDriver.SetAudioQuality(lateSnap.audioQuality);
                    for (int si = 0; si < lateSnap.savedDeviceCount; ++si) {
                        u8 addr[6];
                        if (ParseBtMacString(lateSnap.savedDevices[si].macStr, addr)) {
                            const u8 k = (lateSnap.savedDevices[si].kind != BT_KIND_UNKNOWN)
                                ? lateSnap.savedDevices[si].kind
                                : ClassifyBtDeviceKind(lateSnap.savedDevices[si].classOfDevice);
                            btDriver.SetSavedDeviceMeta(addr, lateSnap.savedDevices[si].name,
                                                        lateSnap.savedDevices[si].classOfDevice, k);
                            if (lateSnap.savedDevices[si].hasLinkKey) {
                                btDriver.SetStoredLinkKey(addr, lateSnap.savedDevices[si].linkKey);
                            }
                        }
                    }
                }
                Remap_Load(g_appsDir);
            }
        }
        bool needSaveNow = false;
        u8 lkAddr[6];
        u8 lkBytes[16];
        while (btDriver.ConsumeNewLinkKey(lkAddr, lkBytes)) {
            char macStr[18];
            FormatBtMacUpper(lkAddr, macStr);
            char hidName[64];
            hidName[0] = '\0';
            u32 hidCod = 0u;
            BtHid_GetSlotMetaByAddr(lkAddr, hidName, sizeof(hidName), hidCod);
            if (hidCod != 0u) {
                const u8 kind = ClassifyBtDeviceKind(hidCod);
                btDriver.SetSavedDeviceMeta(lkAddr, hidName, hidCod, kind);
            }
            if (g_cfgLockInit) {
                EnterCriticalSection(&g_cfgLock);
                UpsertSavedDeviceLocked(macStr, hidName[0] ? hidName : NULL, hidCod, lkBytes);
                LeaveCriticalSection(&g_cfgLock);
                needSaveNow = true;
                LogInfo("[BT-SSP] Link Key persistida en config.ini para [%s].", macStr);
            }
        }

        u8 pAddr[6];
        char pMac[18];
        char pName[64];
        u32 pCod = 0u;
        while (BtHid_ConsumePairedDevice(pAddr, pMac, pName, pCod)) {
            const u32 useCod = (pCod != 0u) ? pCod : 0x002508u;
            const u8 useKind = ClassifyBtDeviceKind(useCod);
            btDriver.SetSavedDeviceMeta(pAddr, pName, useCod, useKind);
            if (g_cfgLockInit) {
                EnterCriticalSection(&g_cfgLock);
                const bool changed = UpsertSavedDeviceLocked(pMac, pName, useCod, NULL);
                LeaveCriticalSection(&g_cfgLock);
                if (changed) {
                    needSaveNow = true;
                    LogInfo("[BT-HID] Dispositivo emparejado guardado: %s [%s].", pName, pMac);
                }
            }
        }

        const bool newSaveRequest = InterlockedExchange(&g_saveConfigRequested, 0) != 0;
        uint32_t lastSaveChange = static_cast<uint32_t>(
            InterlockedCompareExchange(&g_cfgSaveLastChangeMs, 0, 0));
        if (ConfigSaveDebouncePolicy::Observe(newSaveRequest,
                                              static_cast<uint32_t>(loopNowTick),
                                              lastSaveChange)) {
            InterlockedExchange(&g_cfgSaveLastChangeMs, static_cast<LONG>(lastSaveChange));
        }
        if (g_cfgLockInit &&
            ConfigSaveDebouncePolicy::Due(needSaveNow, lastSaveChange,
                                          static_cast<uint32_t>(loopNowTick))) {
            InterlockedExchange(&g_cfgSaveLastChangeMs, 0);
            EnterCriticalSection(&g_cfgLock);
            AnyLinkConfig snap = g_cfg;
            LeaveCriticalSection(&g_cfgLock);
            SaveAnyLinkConfig(g_appsDir, snap);
        }

        // Remapeo: escritura diferida (nunca en el hilo de entrada).
        if (InterlockedExchange(&g_saveRemapRequested, 0) != 0) {
            Remap_Save(g_appsDir);
        }

        // Estado de reconexion automatica (declarado antes de los eventos del
        // adaptador para poder reiniciarlo tambien tras una recuperacion USB).
        static DWORD s_nextAutoConnectMs = 0;
        static LONG  s_autoAttempts = 0;
        static int   s_autoFailCount = 0;
        static bool  s_autoInit = false;
        static bool  s_prevUsbAudioAttached = false;
        static int   s_autoAudioCursor = -1;

        DetectedBtDevice dev;
        if (btDriver.ConsumeAdapterStateChanged(dev)) {
            if (!dev.connected) {
                // Una recuperacion del adaptador tambien reinicia el backoff de audio.
                // Sin esto, tres fallos anteriores podian dejar la reconexion apagada
                // para siempre aunque el dongle ya volviera a estar sano.
                s_autoFailCount = 0;
                s_autoAttempts = 0;
                s_nextAutoConnectMs = AnyLink_NowMs() + 5000u;
                s_autoAudioCursor = -1;
            }
        }

        // Reconexion silenciosa del ultimo dispositivo de AUDIO guardado y recuperacion
        // automatica de audio BT tras desconectar el audio USB.
        {
            if (!s_autoInit) {
                s_autoInit = true;
                s_nextAutoConnectMs = AnyLink_NowMs() + 10000u;
            }
            UsbAudioRuntimeStatus ust;
            memset(&ust, 0, sizeof(ust));
            UsbAudio_GetStatus(ust);
            if (s_prevUsbAudioAttached && !ust.attached) {
                LogInfo("[USB-AUDIO] Dispositivo USB desconectado -> restaurando ruta Bluetooth.");
                if (UsbAudio_GetOutputMode() == 2u) {
                    UsbAudio_SetOutputMode(0u);
                    if (g_cfgLockInit) {
                        EnterCriticalSection(&g_cfgLock);
                        g_cfg.audioOutputMode = 0u;
                        LeaveCriticalSection(&g_cfgLock);
                        InterlockedExchange(&g_saveConfigRequested, 1);
                    }
                }
                s_autoFailCount = 0;
                InterlockedExchange(&g_manualAudioDisconnect, 0);
                s_nextAutoConnectMs = AnyLink_NowMs() + 2000u;
                s_autoAudioCursor = -1;
            }
            s_prevUsbAudioAttached = ust.attached;

            if (InterlockedExchange(&g_autoConnectReset, 0) != 0) {
                s_autoFailCount = 0;
                s_autoAttempts = 0;
                s_nextAutoConnectMs = AnyLink_NowMs() + 15000u;
                s_autoAudioCursor = -1;
            }
            const int connState = btDriver.GetConnectionState();
            if (connState == BT_CONN_A2DP_STREAMING) {
                s_autoFailCount = 0;
                s_autoAudioCursor = -1;
                InterlockedExchange(&g_manualAudioDisconnect, 0);
            } else if (connState == BT_CONN_L2CAP_READY ||
                       connState == BT_CONN_AVDTP_SIGNALING ||
                       connState == BT_CONN_HFP_ACTIVE) {
                // Enlace real establecido: reiniciar solo el contador de fallos.
                // No reiniciar en ACL_PENDING (cada intento fallido de page
                // pasaba por ahi y hacia que el backoff nunca creciera).
                s_autoFailCount = 0;
                s_autoAudioCursor = -1;
            }
            // Con un mando BT activo se espacia el paging saliente para no bloquear
            // la radio. Tras varios fallos se usa un backoff largo, pero NUNCA se
            // desactiva la reconexion para siempre: un auricular que vuelva a estar
            // disponible debe poder recuperarse sin reiniciar la consola.
            if (!UsbAudio_IsUsbRouteEnabled() &&
                btDriver.IsBootGuardReady() &&
                btDriver.IsAdapterReady() && !btDriver.IsScanning() &&
                (connState == BT_CONN_IDLE || connState == BT_CONN_FAILED)) {
                const DWORD nowMs = AnyLink_NowMs();
                if (static_cast<LONG>(nowMs - s_nextAutoConnectMs) >= 0) {
                    if (connState == BT_CONN_FAILED && s_autoAttempts > 0) {
                        ++s_autoFailCount;
                        if (s_autoFailCount <= 3) {
                             LogInfo("[BT-AUTO] Reconexion no completada (intento %d); aplicando backoff.",
                                    static_cast<int>(s_autoFailCount));
                        }
                    }
                    {
                        // Un auricular apagado (p. ej. GM-12) no debe paginarse en
                        // bucle: cada pagina fallida deja al dongle ocupado unos
                        // segundos y, repetida, puede colgar el adaptador. El
                        // backoff crece hasta 10 min; la reconexion entrante o un
                        // escaneo/conexion manual lo reinician al instante.
                        DWORD backoffMs = 30000u;
                        if (s_autoFailCount == 1)      backoffMs = 60000u;
                        else if (s_autoFailCount == 2) backoffMs = 180000u;
                        else if (s_autoFailCount >= 3) backoffMs = 600000u;
                        if (BtHid_GetDeviceCount() != 0u) {
                            // Con mandos HID activos no saturar la radio con
                            // pages de audio fallidos: enfriamiento creciente.
                            if (s_autoFailCount >= 2) backoffMs = 600000u;
                            else if (backoffMs < 180000u) backoffMs = 180000u;
                        }
                        s_nextAutoConnectMs = nowMs + backoffMs;
                        AnyLinkConfig cfgSnap;
                        memset(&cfgSnap, 0, sizeof(cfgSnap));
                        if (g_cfgLockInit) {
                            EnterCriticalSection(&g_cfgLock);
                            cfgSnap = g_cfg;
                            LeaveCriticalSection(&g_cfgLock);
                        }
                        const bool allowAudioAuto =
                            cfgSnap.btAudioEnabled &&
                            cfgSnap.autoReconnect &&
                            (InterlockedCompareExchange(&g_manualAudioDisconnect, 0, 0) == 0);
                        if (cfgSnap.savedDeviceCount > 0) {
                            int pick = -1;
                            bool pickHid = false;
                            if (allowAudioAuto) {
                                const int totalSaved = (cfgSnap.savedDeviceCount > kMaxSavedBtDevices)
                                    ? kMaxSavedBtDevices : cfgSnap.savedDeviceCount;
                                bool audioCand[kMaxSavedBtDevices];
                                memset(audioCand, 0, sizeof(audioCand));
                                for (int si = 0; si < totalSaved; ++si) {
                                    const u8 k = (cfgSnap.savedDevices[si].kind != BT_KIND_UNKNOWN)
                                        ? cfgSnap.savedDevices[si].kind
                                        : ClassifyBtDeviceKind(cfgSnap.savedDevices[si].classOfDevice);
                                    audioCand[si] = (k != BT_KIND_GAMEPAD &&
                                                     k != BT_KIND_KEYBOARD &&
                                                     k != BT_KIND_MOUSE);
                                }
                                // Primera pasada: respetar lastDeviceAddress. Si
                                // falla, el siguiente intento rota al siguiente
                                // audio guardado (evita quedarse con GM-12 apagado).
                                if (s_autoAudioCursor < 0 && cfgSnap.lastDeviceAddress[0] != '\0') {
                                    for (int si = 0; si < totalSaved; ++si) {
                                        if (audioCand[si] &&
                                            _stricmp(cfgSnap.savedDevices[si].macStr,
                                                     cfgSnap.lastDeviceAddress) == 0 &&
                                            totalSaved > 0) {
                                            s_autoAudioCursor = (si + totalSaved - 1) % totalSaved;
                                            break;
                                        }
                                    }
                                }
                                const int nextAudio = BtAudioReconnectPolicy_NextIndex(
                                    audioCand, totalSaved, s_autoAudioCursor);
                                if (nextAudio >= 0) {
                                    pick = nextAudio;
                                    s_autoAudioCursor = nextAudio;
                                }
                            }
                            if (pick < 0) {
                                // Segundo paso: reconectar tambien mandos/teclados/raton HID
                                // guardados que NO esten ya conectados por Bluetooth.
                                // Round-robin para no quedar atascado en el 1er mando apagado (#36).
                                static int s_autoHidCursor = 0;
                                const int totalSaved = cfgSnap.savedDeviceCount;
                                for (int step = 0; step < totalSaved; ++step) {
                                    const int si = (s_autoHidCursor + step) % totalSaved;
                                    const SavedBtDevice& cand = cfgSnap.savedDevices[si];
                                    const u8 k = (cand.kind != BT_KIND_UNKNOWN)
                                        ? cand.kind
                                        : ClassifyBtDeviceKind(cand.classOfDevice);
                                    if (k != BT_KIND_GAMEPAD && k != BT_KIND_KEYBOARD && k != BT_KIND_MOUSE) continue;
                                    if (!cand.hasLinkKey) continue; // sin Link Key requiere pairing manual
                                    if (BtHid_IsMacConnected(cand.macStr)) continue;
                                    pick = si;
                                    pickHid = true;
                                    s_autoHidCursor = (si + 1) % totalSaved;
                                    break;
                                }
                            }
                            if (pick < 0) {
                                if ((s_autoAttempts++ % 4) == 1) {
                                    LogInfo("[BT-AUTO] Sin dispositivos pendientes; esperando reconexion entrante.");
                                }
                            } else {
                                const SavedBtDevice& sd = cfgSnap.savedDevices[pick];
                                BtDiscoveredDevice target;
                                memset(&target, 0, sizeof(target));
                                if (ParseBtMacString(sd.macStr, target.bdAddr)) {
                                    _snprintf(target.macStr, sizeof(target.macStr) - 1, "%s", sd.macStr);
                                    target.macStr[sizeof(target.macStr) - 1] = '\0';
                                    _snprintf(target.name, sizeof(target.name) - 1, "%s",
                                              (sd.name[0] != '\0') ? sd.name : sd.macStr);
                                    target.name[sizeof(target.name) - 1] = '\0';
                                    if (pickHid) {
                                        // CoD de periferico HID para que el stack abra
                                        // HIDP (PSM 0x11/0x13) y no AVDTP.
                                        const u32 codMajor = (sd.classOfDevice >> 8) & 0x1Fu;
                                        target.classOfDevice = (sd.classOfDevice != 0u && codMajor == 0x05u)
                                            ? sd.classOfDevice : 0x002508u;
                                        target.isAudioDevice = false;
                                    } else {
                                        target.classOfDevice = (sd.classOfDevice != 0u) ? sd.classOfDevice : 0x240404u;
                                        target.isAudioDevice = true;
                                    }
                                    if (sd.hasLinkKey) {
                                        btDriver.SetStoredLinkKey(target.bdAddr, sd.linkKey);
                                    }
                                    if (btDriver.StartConnectDevice(target, false)) {
                                        ++s_autoAttempts;
                                        if ((s_autoAttempts % 4) == 1) {
                                            LogInfo("[BT-AUTO] Intento silencioso de reconexion a %s [%s] (%s).",
                                                    target.name, target.macStr, pickHid ? "HID" : "audio");
                                        }
                                        if (pickHid) {
                                            // Los mandos suelen paginar al host: no saturar
                                            // con pages salientes cada 20 s ni acortar un
                                            // backoff largo ya programado por otros fallos.
                                            const DWORD hidNextMs = nowMs + 60000u;
                                            if (static_cast<LONG>(hidNextMs - s_nextAutoConnectMs) > 0) {
                                                s_nextAutoConnectMs = hidNextMs;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        audioCapture.PollTelemetry();
        {
            const DWORD resumeAt = static_cast<DWORD>(InterlockedCompareExchange(&g_mecResumeAtTick, 0, 0));
            if (resumeAt != 0u && static_cast<LONG>(AnyLink_NowMs() - resumeAt) >= 0) {
                InterlockedExchange(&g_mecResumeAtTick, 0);
                if (InterlockedCompareExchange(&g_safeModeActive, 0, 0) == 0 &&
                    InterlockedCompareExchange(&g_cloudGamingModeActive, 0, 0) == 0 &&
                    !audioCapture.IsHookInstalled()) {
                    audioCapture.Initialize();
                    LogInfo("[AUDIO] MEC reactivado tras transicion de titulo.");
                }
            }
        }
        {
            u8 learnedCtrl = 0xFF;
            u8 learnedPort = 0xFF;
            if (btDriver.GetLearnedPort(learnedCtrl, learnedPort)) {
                bool changed = false;
                if (g_cfgLockInit) {
                    EnterCriticalSection(&g_cfgLock);
                    if (g_cfg.btLastCtrl != learnedCtrl || g_cfg.btLastPort != learnedPort) {
                        g_cfg.btLastCtrl = learnedCtrl;
                        g_cfg.btLastPort = learnedPort;
                        changed = true;
                    }
                    LeaveCriticalSection(&g_cfgLock);
                }
                if (changed) {
                    InterlockedExchange(&g_saveConfigRequested, 1);
                    LogInfo("[BT-COLD] Puerto del dongle guardado: c=%u p=%u.",
                            static_cast<unsigned>(learnedCtrl), static_cast<unsigned>(learnedPort));
                }
            }
        }
        UsbAudio_TickPassive();
        UsbEnet_TickPassive();
        HidUsb_TickPassive();
        AmpJack_TickPassive();
        UpdateTitleGate();
        if (!initCfg.safeMode && !initCfg.cloudGamingMode) {
            Xv_Tick();
            GuidePanel_Tick();
        }

        // Latido cada 60 s: si la consola se congela, la ultima linea del log
        // dice hasta donde llego el bucle principal y en que estado estaba el BT.
        {
            static AnyLinkHeartbeatGate s_heartbeatGate = { 0u, false };
            const unsigned long beatNow = AnyLink_NowMs();
            if (AnyLinkHeartbeatDue(s_heartbeatGate, beatNow, 60000u)) {
                LogInfo("[BT] latido t=%u conn=%d ready=%d scan=%d stream=%d hid=%u ipc=%ld",
                        static_cast<unsigned>(beatNow),
                        static_cast<int>(btDriver.GetConnectionState()),
                        btDriver.IsAdapterReady() ? 1 : 0,
                        btDriver.IsScanning() ? 1 : 0,
                        btDriver.IsStreamActive() ? 1 : 0,
                        static_cast<unsigned>(BtHid_GetDeviceCount()),
                        static_cast<long>(InterlockedCompareExchange(&g_ipcReady, 0, 0)));
            }
        }

        Sleep(100);
    }

    InterlockedExchange(&g_ipcReady, 0);
    // Orden seguro: detener captura MEC, panel guia, mandos virtuales y USBD
    // ANTES de que AmpJack libere g_ports y sus detours XVoiced*.
    audioCapture.Shutdown();
    GuidePanel_Shutdown();
    Xv_Shutdown();
    UsbAudio_Shutdown();
    UsbEnet_Shutdown();
    btDriver.Shutdown();
    AmpJack_Shutdown();
    XInputCaps_RestorePatch();
    UsbdSec_RestorePatch();
    g_audioCapturePtr = NULL;
    g_btDriverPtr = NULL;
    g_pipelinePtr = NULL;

    if (g_cfgLockInit) {
        DeleteCriticalSection(&g_cfgLock);
        g_cfgLockInit = false;
    }
    if (g_titleLockInit) {
        DeleteCriticalSection(&g_titleLock);
        g_titleLockInit = false;
    }
}

DWORD WINAPI AnyLinkMonitorThread(LPVOID lpParam) {
    // LÃNEA 1: Prueba de vida inmediata vÃ­a NtCreateFile/NtWriteFile ANTES de boot.lock o USBD.
    WriteAliveProofRaw(lpParam);
    LogInitEarly();

    DWORD excCode = 0;
    void* excAddr = NULL;
    bool faulted = false;

    __try {
        RunAnyLinkMain(lpParam);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        excCode = GetExceptionCode();
        faulted = true;
    }

    if (faulted) {
        SafeShutdown("AnyLinkMonitorThread", excCode, excAddr);
    }
    return 0;
}
#endif

} // namespace

// ============================================================================
// Exports IPC oficiales (@1 .. @10) para AnyLink 360 Manager
// ============================================================================

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_GetVersion() {
    return ANYLINK_IPC_VERSION;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_GetReleaseVersion() {
    return ANYLINK_RELEASE_VERSION;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_GetBuildVariant() {
    return kBuildVariantId;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_GetPluginPath(char* outPath, unsigned long outSize) {
    if (!outPath || outSize < 2u) return 0u;
    outPath[0] = '\0';
#ifdef _XBOX
    if (!g_pluginModule) return 0u;
    char tmp[260];
    if (!ExtractPluginLoadPath(g_pluginModule, tmp, sizeof(tmp))) return 0u;
    if (strlen(tmp) >= outSize) return 0u;
    strcpy(outPath, tmp);
    return static_cast<unsigned long>(strlen(outPath));
#else
    return 0u;
#endif
}

static void AppendMergedHidSlot(const HidUsbStatus& slot, u8 assignedPlayer,
                                struct AnyLinkHidStatus* outStatus,
                                unsigned char& mergedCount,
                                unsigned char& mergedPads,
                                unsigned char& mergedMask) {
    if (!outStatus || mergedCount >= 4u || slot.attached == 0u) return;
    AnyLinkHidSlotInfo& dst = outStatus->slots[mergedCount];
    dst.attached  = slot.attached;
    dst.ready     = slot.ready;
    dst.kind      = slot.kind;
    dst.battery   = slot.battery;
    dst.brand     = slot.brand;
    dst.model     = slot.model;
    dst.protocol  = slot.hidProtocol;
    dst.transport = static_cast<unsigned char>(
        (slot.transport & 0x0Fu) | ((assignedPlayer < 4u) ? ((assignedPlayer + 1u) << 4) : 0u));
    dst.vid       = slot.vid;
    dst.pid       = slot.pid;
    dst.buttons   = slot.pad.buttons;
    dst.reports   = slot.reports;
    dst.leftTrigger = slot.pad.leftTrigger;
    dst.rightTrigger = slot.pad.rightTrigger;
    dst.hat = slot.pad.hat;
    dst.leftX = slot.pad.leftX;
    dst.leftY = slot.pad.leftY;
    dst.rightX = slot.pad.rightX;
    dst.rightY = slot.pad.rightY;
    _snprintf(dst.name, sizeof(dst.name) - 1, "%s", slot.name);
    dst.name[sizeof(dst.name) - 1] = '\0';
    mergedMask |= static_cast<unsigned char>(1u << mergedCount);
    if (slot.kind == HID_KIND_GAMEPAD || slot.kind == HID_KIND_MULTI) {
        ++mergedPads;
    }
    ++mergedCount;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_GetHidStatus(struct AnyLinkHidStatus* outStatus) {
#ifdef _XBOX
    __try {
        if (!outStatus || !IsMemoryAddressValid(outStatus)) {
            return 0u;
        }
        memset(outStatus, 0, sizeof(AnyLinkHidStatus));
        outStatus->magic      = ANYLINK_IPC_MAGIC;
        outStatus->version    = ANYLINK_IPC_VERSION;
        outStatus->structSize = static_cast<unsigned int>(sizeof(AnyLinkHidStatus));

        HidUsbStatus st;
        HidUsb_GetStatus(st);
        const u32 usbCount = st.count;
        HidUsbStatus btFirst;
        memset(&btFirst, 0, sizeof(btFirst));
        const bool hasBtFirst = BtHid_GetSlotStatus(0u, btFirst);
        if (usbCount == 0u && hasBtFirst) {
            st = btFirst;
        }
        outStatus->attached      = st.attached;
        outStatus->ready         = st.ready;
        outStatus->kind          = st.kind;
        outStatus->brand         = st.brand;
        outStatus->model         = st.model;
        outStatus->hidProtocol   = st.hidProtocol;
        outStatus->transport     = st.transport;
        outStatus->ifNum         = st.ifNum;
        outStatus->protocol      = st.protocol;
        outStatus->epAddr        = st.epAddr;
        outStatus->interval      = st.interval;
        outStatus->battery       = st.battery;
        outStatus->vid           = st.vid;
        outStatus->pid           = st.pid;
        outStatus->maxPacket     = st.maxPacket;
        outStatus->reportLen     = st.reportLen;
        outStatus->reports       = st.reports;
        outStatus->lastReportMs  = st.lastReportMs;
        outStatus->generation    = HidUsb_GetGeneration() + BtHid_GetGeneration();
        outStatus->buttons       = st.pad.buttons;
        outStatus->rawButtons    = Hid_RawWithDpad(st.pad);
        outStatus->language      = Lang_Get();
        outStatus->theme         = g_uiTheme;
        outStatus->managerAdvanced = g_cfg.managerAdvanced ? 1u : 0u;

        KbmConfig kbmCfg;
        Kbm_GetConfig(kbmCfg);
        outStatus->kbmEnabled     = kbmCfg.enabled ? 1u : 0u;
        outStatus->kbmSensitivity = kbmCfg.mouseSensitivity;
        outStatus->kbmDeadzone    = kbmCfg.deadzone;
        outStatus->kbmInvertY     = kbmCfg.invertY ? 1u : 0u;
        outStatus->kbmActive      = Kbm_IsActive() ? 1u : 0u;
        outStatus->kbmLastKey     = Kbm_GetLastKey();
        outStatus->kbmLastMouse   = Kbm_GetLastMouseButton();
        outStatus->kbmKeySeq      = Kbm_GetLastKeySeq();
        outStatus->kbmMouseSeq    = Kbm_GetLastMouseSeq();
        for (int ki = 0; ki < KBM_ACTION_COUNT; ++ki) {
            outStatus->kbmKeyMap[ki] = static_cast<unsigned char>(kbmCfg.keyMap[ki]);
        }
        for (int mi = 0; mi < KBM_MOUSE_ACTION_COUNT; ++mi) {
            outStatus->kbmMouseMap[mi] = kbmCfg.mouseMap[mi];
        }
        outStatus->kbmSensitivityY  = kbmCfg.mouseSensitivityY;
        outStatus->kbmSmoothing     = kbmCfg.smoothing;
        outStatus->kbmPreset        = kbmCfg.basePreset;
        outStatus->kbmActiveTitleId = Kbm_GetActiveTitleId();
        Remap_GetAll(outStatus->remap);
        outStatus->leftTrigger   = st.pad.leftTrigger;
        outStatus->rightTrigger  = st.pad.rightTrigger;
        outStatus->hat           = st.pad.hat;
        outStatus->leftX         = st.pad.leftX;
        outStatus->leftY         = st.pad.leftY;
        outStatus->rightX        = st.pad.rightX;
        outStatus->rightY        = st.pad.rightY;
        outStatus->keyboardConnected = st.keyboard.valid;
        outStatus->mouseConnected    = st.mouse.valid;
        outStatus->lastKey       = st.keyboard.lastKey;
        outStatus->mouseButtons  = static_cast<unsigned char>(st.mouse.buttons & 0xFFu);
        outStatus->mouseDx       = st.mouse.deltaX;
        outStatus->mouseDy       = st.mouse.deltaY;
        outStatus->injectActive     = Xv_IsActive() ? 1u : 0u;
        outStatus->injectAvailable  = Xv_IsAvailable() ? 1u : 0u;
        outStatus->injectUser       = Xv_GetUserIndex();
        outStatus->leftMotor     = Xv_GetLeftMotor();
        outStatus->rightMotor    = Xv_GetRightMotor();
        outStatus->conflicts     = Compat_HasConflict() ? 1u : 0u;
        outStatus->options       = static_cast<unsigned char>(
            (HidUsb_IsEnabled() ? 1u : 0u) |
            (HidUsb_GetGenericMode() ? 2u : 0u) |
            (HidUsb_GetKeyboardMouse() ? 4u : 0u) |
            (Xv_IsEnabled() ? 8u : 0u) |
            (GuidePanel_IsEnabled() ? 16u : 0u));
        _snprintf(outStatus->name, sizeof(outStatus->name) - 1, "%s", st.name);
        _snprintf(outStatus->lastErrorText, sizeof(outStatus->lastErrorText) - 1, "%s", st.lastError);
        _snprintf(outStatus->conflictText, sizeof(outStatus->conflictText) - 1, "%s", Compat_GetText());
        outStatus->name[sizeof(outStatus->name) - 1] = '\0';
        outStatus->lastErrorText[sizeof(outStatus->lastErrorText) - 1] = '\0';
        outStatus->conflictText[sizeof(outStatus->conflictText) - 1] = '\0';

        // Multi-slot: lista compacta para el Manager (hasta 4 dispositivos USB + BT HID),
        // incluyendo jugador asignado (P1..P4) en el nibble alto de slot.transport y mascara en reservedHid.
        unsigned char mergedCount   = 0u;
        unsigned char mergedPads    = 0u;
        unsigned char mergedMask    = 0u;
        for (unsigned int si = 0u; si < 4u && mergedCount < 4u; ++si) {
            HidUsbStatus slot;
            if (HidUsb_GetSlotStatus(si, slot) && slot.attached != 0u) {
                const u8 pIdx = Xv_GetPlayerForSource(XV_SRC_USB, static_cast<u8>(si));
                AppendMergedHidSlot(slot, pIdx, outStatus, mergedCount, mergedPads, mergedMask);
            }
        }
        for (unsigned int bi = 0u; bi < static_cast<unsigned int>(BT_HID_MAX_SLOTS) && mergedCount < 4u; ++bi) {
            HidUsbStatus slot;
            if (BtHid_GetSlotStatus(bi, slot) && slot.attached != 0u) {
                const u8 pIdx = Xv_GetPlayerForSource(XV_SRC_BT, static_cast<u8>(bi));
                AppendMergedHidSlot(slot, pIdx, outStatus, mergedCount, mergedPads, mergedMask);
            }
        }
        if ((BleHogp_IsConnected() || BleHogp_IsPadReady()) && mergedCount < 4u) {
            HidUsbStatus bleSlot;
            memset(&bleSlot, 0, sizeof(bleSlot));
            bleSlot.attached    = 1u;
            bleSlot.ready       = BleHogp_IsPadReady() ? 1u : 0u;
            bleSlot.kind        = HID_KIND_GAMEPAD;
            bleSlot.brand       = HID_BRAND_MICROSOFT;
            bleSlot.model       = HID_MODEL_XBOX_SERIES;
            bleSlot.hidProtocol = HID_PROTO_XINPUT;
            bleSlot.transport   = 2u; // Bluetooth / BLE
            bleSlot.battery     = 0xFFu;
            bleSlot.reports     = BleHogp_GetReportCount();
            BleHogp_GetPadState(bleSlot.pad);
            BleHogp_GetDisplayName(bleSlot.name);
            const u8 pIdx = Xv_GetPlayerForSource(XV_SRC_BLE, 0u);
            AppendMergedHidSlot(bleSlot, pIdx, outStatus, mergedCount, mergedPads, mergedMask);
        }
        outStatus->deviceCount  = mergedCount;
        outStatus->gamepadCount = mergedPads;
        outStatus->slotsUsed    = mergedMask;
        outStatus->reservedHid  = Xv_GetActiveMask();
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)outStatus;
    return 0u;
#endif
}

// bits: 0 captura HID, 1 generico, 2 teclado/raton, 3 inyeccion, 4 panel guia
extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetHidOptions(unsigned long mask) {
#ifdef _XBOX
    __try {
        HidUsb_SetEnabled((mask & 1u) != 0u);
        HidUsb_SetGenericMode((mask & 2u) != 0u);
        HidUsb_SetKeyboardMouse((mask & 4u) != 0u);
        Kbm_SetEnabled((mask & 4u) != 0u);
        Xv_SetEnabled((mask & 8u) != 0u);
        if (g_cfgLockInit) {
            EnterCriticalSection(&g_cfgLock);
            g_cfg.hidEnabled       = (mask & 1u) != 0u;
            g_cfg.hidGeneric       = (mask & 2u) != 0u;
            g_cfg.hidKeyboardMouse = (mask & 4u) != 0u;
            g_cfg.hidInject        = (mask & 8u) != 0u;
            g_cfg.guideQuickPanel  = (mask & 16u) != 0u;
            LeaveCriticalSection(&g_cfgLock);
            InterlockedExchange(&g_saveConfigRequested, 1);
        }
        GuidePanel_SetEnabled((mask & 16u) != 0u);
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)mask;
    return 0u;
#endif
}

// --- Emulacion por titulo (exceptions.ini / seen_titles.txt) ---------------
// Devuelve una linea "0xXXXXXXXX\n" por titulo. El Manager lo parsea.
extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_GetTitleExceptions(char* outText, unsigned long outSize) {
#ifdef _XBOX
    __try {
        if (!outText || outSize == 0u || !IsMemoryAddressValid(outText)) return 0u;
        outText[0] = '\0';
        unsigned long used = 0u;
        const bool locked = g_titleLockInit;
        if (locked) EnterCriticalSection(&g_titleLock);
        const int n = TitleGate_Count();
        for (int i = 0; i < n; ++i) {
            char line[20];
            _snprintf(line, sizeof(line), "0x%08X\n", TitleGate_GetAt(i));
            line[sizeof(line) - 1] = '\0';
            const unsigned long len = static_cast<unsigned long>(strlen(line));
            if (used + len + 1u > outSize) break;
            memcpy(outText + used, line, len);
            used += len;
        }
        outText[used] = '\0';
        if (locked) LeaveCriticalSection(&g_titleLock);
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)outText; (void)outSize; return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_GetSeenTitles(char* outText, unsigned long outSize) {
#ifdef _XBOX
    __try {
        if (!outText || outSize == 0u || !IsMemoryAddressValid(outText)) return 0u;
        outText[0] = '\0';
        unsigned long used = 0u;
        const bool locked = g_titleLockInit;
        if (locked) EnterCriticalSection(&g_titleLock);
        const int n = TitleGate_SeenCount();
        for (int i = 0; i < n; ++i) {
            char line[20];
            _snprintf(line, sizeof(line), "0x%08X\n", TitleGate_GetSeenAt(i));
            line[sizeof(line) - 1] = '\0';
            const unsigned long len = static_cast<unsigned long>(strlen(line));
            if (used + len + 1u > outSize) break;
            memcpy(outText + used, line, len);
            used += len;
        }
        outText[used] = '\0';
        if (locked) LeaveCriticalSection(&g_titleLock);
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)outText; (void)outSize; return 0u;
#endif
}

// excluded != 0 -> el titulo NO recibe el mando virtual Xbox 360.
extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetTitleException(unsigned long titleId, unsigned long excluded) {
#ifdef _XBOX
    __try {
        if (titleId == 0u) return 0u;
        bool changed = false;
        const bool locked = g_titleLockInit;
        if (locked) EnterCriticalSection(&g_titleLock);
        changed = TitleGate_SetExcluded(static_cast<unsigned int>(titleId), excluded != 0u);
        if (changed) TitleGate_Save();
        if (locked) LeaveCriticalSection(&g_titleLock);
        if (changed && static_cast<unsigned int>(titleId) ==
                       static_cast<unsigned int>(InterlockedCompareExchange(&g_currentTitleId, 0, 0))) {
            Xv_SetTitleEmulationAllowed(excluded == 0u);
        }
        return changed ? 1u : 0u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)titleId; (void)excluded; return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_RemoveTitleException(unsigned long titleId) {
    return AnyLink360_SetTitleException(titleId, 0u);
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_GetCurrentTitleId() {
#ifdef _XBOX
    return static_cast<unsigned long>(InterlockedCompareExchange(&g_currentTitleId, 0, 0));
#else
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetGuideSuppress(unsigned long suppress) {
    // El Manager activa esto mientras captura botones en el asistente de remapeo:
    // el boton Guide se captura en vez de abrir la Guia Xbox.
    Xv_SetGuideSuppress(suppress != 0u);
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_GetConflictText(char* outText, unsigned long outSize) {
#ifdef _XBOX
    __try {
        if (!outText || outSize == 0u || !IsMemoryAddressValid(outText)) return 0u;
        _snprintf(outText, outSize - 1, "%s", Compat_GetText());
        outText[outSize - 1] = '\0';
        return Compat_HasConflict() ? 1u : 0u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)outText;
    (void)outSize;
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetRemap(unsigned long target, unsigned long physicalButton) {
    if (target >= REMAP_COUNT || physicalButton > 255u) return 0u;
    Remap_Set(static_cast<u8>(target), static_cast<u8>(physicalButton));
    InterlockedExchange(&g_saveRemapRequested, 1);
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_ResetRemap() {
    Remap_Reset();
    InterlockedExchange(&g_saveRemapRequested, 1);
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SaveRemap() {
    InterlockedExchange(&g_saveRemapRequested, 1);
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetRemapAxis(unsigned long axis, unsigned long source, unsigned long invert) {
    if (axis >= REMAP_AXIS_COUNT || source > REMAP_AXIS_SRC_RT) return 0u;
    Remap_SetAxis(static_cast<u8>(axis), static_cast<u8>(source), invert != 0u);
    InterlockedExchange(&g_saveRemapRequested, 1);
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetSwapAB(unsigned long enabled) {
    Remap_SetSwapAB(enabled != 0u);
    InterlockedExchange(&g_saveRemapRequested, 1);
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetLsToDpad(unsigned long enabled) {
    Remap_SetLsToDpad(enabled != 0u);
    InterlockedExchange(&g_saveRemapRequested, 1);
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_GetLsToDpad() {
    return Remap_GetLsToDpad() ? 1u : 0u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetGuitarMode(unsigned long enabled) {
    Remap_SetGuitarMode(enabled != 0u);
    InterlockedExchange(&g_saveRemapRequested, 1);
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetVibrationScale(unsigned long percent) {
    if (percent > 100u) percent = 100u;
    Config_SetVibrationScale(static_cast<u8>(percent));
    if (g_cfgLockInit) {
        EnterCriticalSection(&g_cfgLock);
        g_cfg.vibrationScale = static_cast<u8>(percent);
        LeaveCriticalSection(&g_cfgLock);
        InterlockedExchange(&g_saveConfigRequested, 1);
    }
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_GetVibrationScale() {
    return static_cast<unsigned long>(Config_GetVibrationScale());
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetImpulseTriggers(unsigned long enabled) {
    const bool on = (enabled != 0u);
    Config_SetImpulseTriggers(on);
    if (g_cfgLockInit) {
        EnterCriticalSection(&g_cfgLock);
        g_cfg.impulseTriggers = on;
        LeaveCriticalSection(&g_cfgLock);
        InterlockedExchange(&g_saveConfigRequested, 1);
    }
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_GetImpulseTriggers() {
    return Config_GetImpulseTriggers() ? 1u : 0u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetCloudGamingMode(unsigned long enabled) {
    const bool on = (enabled != 0u);
    Config_SetCloudGamingMode(on);
    if (g_cfgLockInit) {
        EnterCriticalSection(&g_cfgLock);
        g_cfg.cloudGamingMode = on;
        LeaveCriticalSection(&g_cfgLock);
        InterlockedExchange(&g_saveConfigRequested, 1);
    }
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_GetCloudGamingMode() {
    return Config_GetCloudGamingMode() ? 1u : 0u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_GetRemapExt(struct AnyLinkRemapExt* outExt) {
    if (!outExt) return 0u;
    memset(outExt, 0, sizeof(*outExt));
    outExt->magic   = 0x524D4150u; // 'RMAP'
    outExt->version = 2u;
    outExt->swapAB  = Remap_GetSwapAB() ? 1u : 0u;
    for (int i = 0; i < REMAP_AXIS_COUNT; ++i) {
        outExt->axisSource[i] = Remap_GetAxisSource(static_cast<u8>(i));
        outExt->axisInvert[i] = Remap_GetAxisInvert(static_cast<u8>(i)) ? 1u : 0u;
    }
    outExt->guitarMode = Remap_GetGuitarMode() ? 1u : 0u;
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetLanguage(unsigned long language) {
    if (language >= LANG_COUNT) return 0u;
    Lang_Set(static_cast<u8>(language));
    if (g_cfgLockInit) {
        EnterCriticalSection(&g_cfgLock);
        g_cfg.language = static_cast<u8>(language);
        LeaveCriticalSection(&g_cfgLock);
        InterlockedExchange(&g_saveConfigRequested, 1);
    }
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetTheme(unsigned long theme) {
    if (theme > 4u) return 0u;
    g_uiTheme = static_cast<u8>(theme);
    if (g_cfgLockInit) {
        EnterCriticalSection(&g_cfgLock);
        g_cfg.uiTheme = static_cast<u8>(theme);
        LeaveCriticalSection(&g_cfgLock);
        InterlockedExchange(&g_saveConfigRequested, 1);
    }
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetManagerAdvanced(unsigned long enabled) {
    if (g_cfgLockInit) {
        EnterCriticalSection(&g_cfgLock);
        g_cfg.managerAdvanced = (enabled != 0u);
        LeaveCriticalSection(&g_cfgLock);
        InterlockedExchange(&g_saveConfigRequested, 1);
    }
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetDs4Audio(unsigned long enabled) {
    const bool on = (enabled != 0u);
    HidUsb_SetDs4AudioEnabled(on);
    BtHid_SetDs4AudioEnabled(on);
    UsbAudio_SetDualSenseAudioEnabled(on);
    if (g_cfgLockInit) {
        EnterCriticalSection(&g_cfgLock);
        g_cfg.ds4AudioEnabled = on;
        LeaveCriticalSection(&g_cfgLock);
        InterlockedExchange(&g_saveConfigRequested, 1);
    }
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetKbmEnabled(unsigned long enabled) {
    const bool on = (enabled != 0u);
    Kbm_SetEnabled(on);
    HidUsb_SetKeyboardMouse(on);
    if (g_cfgLockInit) {
        EnterCriticalSection(&g_cfgLock);
        g_cfg.hidKeyboardMouse = on;
        LeaveCriticalSection(&g_cfgLock);
        InterlockedExchange(&g_saveConfigRequested, 1);
    }
    return 1u;
}

static void KbmStoreConfig(const KbmConfig& cfg) {
    Kbm_SetConfig(cfg);
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetKbmSensitivity(unsigned long value) {
    KbmConfig cfg;
    Kbm_GetConfig(cfg);
    cfg.mouseSensitivity = static_cast<u8>((value < 1u) ? 1u : ((value > 100u) ? 100u : value));
    KbmStoreConfig(cfg);
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetKbmDeadzone(unsigned long value) {
    KbmConfig cfg;
    Kbm_GetConfig(cfg);
    cfg.deadzone = static_cast<u8>((value > 40u) ? 40u : value);
    KbmStoreConfig(cfg);
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetKbmInvertY(unsigned long enabled) {
    KbmConfig cfg;
    Kbm_GetConfig(cfg);
    cfg.invertY = (enabled != 0u) ? 1u : 0u;
    KbmStoreConfig(cfg);
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetKbmKey(unsigned long action, unsigned long keyUsage) {
    if (action >= KBM_ACTION_COUNT || keyUsage > 0xFFu) return 0u;
    Kbm_SetKey(static_cast<u8>(action), static_cast<u16>(keyUsage));
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetKbmMouse(unsigned long action, unsigned long button) {
    if (action >= KBM_MOUSE_ACTION_COUNT) return 0u;
    Kbm_SetMouse(static_cast<u8>(action), static_cast<u8>((button > 5u) ? 5u : button));
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_ResetKbm() {
    Kbm_Reset();
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_GetKbmProfiles(char* outText, unsigned long outSize) {
#ifdef _XBOX
    __try {
        if (!outText || outSize < 2u || !IsMemoryAddressValid(outText)) return 0u;
        return Kbm_BuildProfilesText(outText, static_cast<size_t>(outSize)) ? 1u : 0u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    if (!outText || outSize < 2u) return 0u;
    return Kbm_BuildProfilesText(outText, static_cast<size_t>(outSize)) ? 1u : 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SaveKbmProfile(unsigned long titleId, const char* name) {
    return Kbm_SaveTitleProfile(static_cast<unsigned int>(titleId), name) ? 1u : 0u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_LoadKbmProfile(unsigned long titleId) {
    return Kbm_LoadTitleProfile(static_cast<unsigned int>(titleId)) ? 1u : 0u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_DeleteKbmProfile(unsigned long titleId) {
    return Kbm_DeleteTitleProfile(static_cast<unsigned int>(titleId)) ? 1u : 0u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_DuplicateKbmProfile(unsigned long srcTitleId, unsigned long dstTitleId, const char* name) {
    return Kbm_DuplicateTitleProfile(static_cast<unsigned int>(srcTitleId),
                                     static_cast<unsigned int>(dstTitleId), name) ? 1u : 0u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetKbmPreset(unsigned long preset) {
    if (preset >= KBM_PRESET_COUNT) return 0u;
    Kbm_SetPreset(static_cast<u8>(preset));
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetKbmSensitivityY(unsigned long value) {
    Kbm_SetSensitivityY(static_cast<u8>((value < 1u) ? 1u : ((value > 100u) ? 100u : value)));
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetKbmSmoothing(unsigned long value) {
    Kbm_SetSmoothing(static_cast<u8>((value > 100u) ? 100u : value));
    return 1u;
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_DisconnectControllers() {
#ifdef _XBOX
    __try {
        if (InterlockedCompareExchange(&g_ipcReady, 0, 0) == 0 || !g_btDriverPtr) {
            return 0u;
        }
        g_btDriverPtr->DisconnectAllControllers();
        LogInfo("[HID] Solicitud IPC: desconectar todos los mandos BT.");
        ShowConsoleNotification(LT(LT_BT_DISCONNECT_PADS));
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_FactoryReset() {
#ifdef _XBOX
    __try {
        if (InterlockedCompareExchange(&g_ipcReady, 0, 0) == 0) {
            return 0u;
        }
        if (g_btDriverPtr) {
            InterlockedExchange(&g_manualAudioDisconnect, 1);
            if (g_btDriverPtr->GetConnectionState() != 0) {
                g_btDriverPtr->DisconnectActiveDevice();
            }
            g_btDriverPtr->DisconnectAllControllers();
            g_btDriverPtr->ClearStoredLinkKey();
            g_btDriverPtr->SetAudioProfileMode(0);
            g_btDriverPtr->SetTestToneEnabled(false);
        }

        Remap_Reset();
        if (g_appsDir[0] != '\0') {
            Remap_Save(g_appsDir);
        } else {
            InterlockedExchange(&g_saveRemapRequested, 1);
        }
        Kbm_Reset();

        AnyLinkConfig snap;
        ResetDefaultConfig(snap);
        if (g_cfgLockInit) {
            EnterCriticalSection(&g_cfgLock);
            ResetDefaultConfig(g_cfg);
            snap = g_cfg;
            LeaveCriticalSection(&g_cfgLock);
        } else {
            g_cfg = snap;
        }

        if (g_audioCapturePtr) {
            g_audioCapturePtr->SetVolumeAndMute(snap.audioVolume, snap.audioMuted);
        }
        if (g_pipelinePtr) {
            g_pipelinePtr->Configure(snap.audioVolume, snap.audioMuted,
                                     snap.micVolume, snap.micEnabled, snap.micMuted);
        }
        UsbAudio_SetOutputMode(snap.audioOutputMode);
        UsbAudio_SetVolume(snap.usbVolume);
        UsbAudio_SetMute(snap.usbMuted);
        UsbAudio_SetChannelMode(snap.usbChannelMode);
        Config_SetMicControl(snap.micVolume, snap.micEnabled, snap.micMuted);

        HidUsb_SetEnabled(snap.hidEnabled);
        HidUsb_SetGenericMode(snap.hidGeneric);
        HidUsb_SetKeyboardMouse(snap.hidKeyboardMouse);
        HidUsb_SetDs4AudioEnabled(snap.ds4AudioEnabled);
        BtHid_SetDs4AudioEnabled(snap.ds4AudioEnabled);
        UsbAudio_SetDualSenseAudioEnabled(snap.ds4AudioEnabled);
        Xv_SetSafeHooks(snap.xinputSafeHooks);
        Xv_SetEnabled(snap.hidInject);
        GuidePanel_SetEnabled(snap.guideQuickPanel);
        Lang_Set(snap.language);
        if (g_btDriverPtr) {
            g_btDriverPtr->SetOhciRescanEnabled(snap.btOhciRescan);
            g_btDriverPtr->SetBleEnabled(snap.btBleEnabled);
            g_btDriverPtr->SetHciCommandTimeoutMs(snap.btHciCmdTimeoutMs);
        }
        g_uiTheme = snap.uiTheme;

        if (g_appsDir[0] != '\0') {
            SaveAnyLinkConfig(g_appsDir, snap);
        } else {
            InterlockedExchange(&g_saveConfigRequested, 1);
        }
        LogInfo("[CFG] Restauracion de fabrica completada (opciones + BT + mapeo).");
        ShowConsoleNotification(LT(LT_FACTORY_RESTORED));
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_GetStatus(struct AnyLinkIpcStatus* outStatus) {
#ifdef _XBOX
    __try {
        if (!outStatus || !IsMemoryAddressValid(outStatus)) {
            return 0u;
        }
        memset(outStatus, 0, sizeof(AnyLinkIpcStatus));
        outStatus->magic      = ANYLINK_IPC_MAGIC;
        outStatus->version    = ANYLINK_IPC_VERSION;
        outStatus->structSize = static_cast<unsigned int>(sizeof(AnyLinkIpcStatus));

        // El modulo puede estar cargado y exportar IPC aunque el daemon no haya
        // terminado de inicializar. No anunciar un estado valido hasta g_ipcReady;
        // en Modo Seguro (IPC listo, sin driver BT) si se devuelve estado vacio.
        if (InterlockedCompareExchange(&g_ipcReady, 0, 0) == 0) {
            return 0u;
        }
        if (!g_btDriverPtr) {
            return 1u;
        }

        UsbBtDriver* drv = g_btDriverPtr;
        AudioCapture* cap = g_audioCapturePtr;

        BtAdapterInfo info;
        drv->GetAdapterInfo(info);
        outStatus->dongleConnected = info.usbAttached ? 1u : 0u;
        outStatus->hciReady        = (info.usbAttached && info.hciReady) ? 1u : 0u;
        outStatus->isScanning      = drv->IsScanning() ? 1u : 0u;
        outStatus->vendorId        = info.vendorId;
        outStatus->productId       = info.productId;
        outStatus->hciVersion      = info.hciVersion;
        outStatus->streamActive    = drv->IsStreamActive() ? 1u : 0u;
        outStatus->testToneActive  = drv->IsTestToneActive() ? 1u : 0u;
        outStatus->connState       = static_cast<unsigned int>(drv->GetConnectionState());

        if (info.profile.name) {
            _snprintf(outStatus->adapterName, sizeof(outStatus->adapterName) - 1, "%s", info.profile.name);
        }
        _snprintf(outStatus->hciVersionStr, sizeof(outStatus->hciVersionStr) - 1, "%s", info.hciVersionStr);
        _snprintf(outStatus->adapterMac, sizeof(outStatus->adapterMac) - 1, "%s", info.macStr);

        // Diagnostico de adaptador/firmware (IPC 4.2, Fase 0).
        outStatus->btDiagValid         = 1u;
        outStatus->btDiagDevClass      = info.devClass;
        outStatus->btDiagDevSubClass   = info.devSubClass;
        outStatus->btDiagDevProtocol   = info.devProtocol;
        outStatus->btDiagIfNum         = info.matchedInterface;
        outStatus->btDiagAltSetting    = info.matchedAltSetting;
        outStatus->btDiagMatchedBy     = info.matchedBy;
        outStatus->btDiagFirmwareState = info.firmwareState;
        outStatus->btDiagIntrAddr      = info.intrInAddr;
        outStatus->btDiagIntrInterval  = info.intrInInterval;
        outStatus->btDiagIntrMaxPkt    = info.intrInMaxPkt;
        outStatus->btDiagHasBulkIn     = info.hasBulkIn ? 1u : 0u;
        outStatus->btDiagBulkInAddr    = info.bulkInAddr;
        outStatus->btDiagBulkInMaxPkt  = info.bulkInMaxPkt;
        outStatus->btDiagHasBulkOut    = info.hasBulkOut ? 1u : 0u;
        outStatus->btDiagBulkOutAddr   = info.bulkOutAddr;
        outStatus->btDiagBulkOutMaxPkt = info.bulkOutMaxPkt;
        outStatus->btDiagPreHciVersion = info.preHciVersion;
        outStatus->btDiagPreLmpVersion = info.preLmpVersion;
        outStatus->btDiagPostHciVersion = info.postHciVersion;
        outStatus->btDiagPostLmpVersion = info.postLmpVersion;
        outStatus->btDiagHciRevision   = info.hciRevision;
        outStatus->btDiagManufacturerId = info.manufacturerId;
        outStatus->btDiagLmpSubversion = info.lmpSubversion;
        outStatus->btDiagPreHciRevision = info.preHciRevision;
        outStatus->btDiagPreManufacturerId = info.preManufacturerId;
        outStatus->btDiagPreLmpSubversion = info.preLmpSubversion;
        outStatus->btDiagPostHciRevision = info.postHciRevision;
        outStatus->btDiagPostManufacturerId = info.postManufacturerId;
        outStatus->btDiagPostLmpSubversion = info.postLmpSubversion;
        outStatus->btDiagQuirks        = info.quirks;
        outStatus->btDiagDropEvents    = info.dropEvents;
        outStatus->btDiagDropAcl       = info.dropAcl;
        outStatus->btDiagUsbErrors     = info.usbErrors;
        _snprintf(outStatus->btDiagFamily, sizeof(outStatus->btDiagFamily) - 1, "%s", info.chipsetFamily);
        _snprintf(outStatus->btDiagFirmwareFile, sizeof(outStatus->btDiagFirmwareFile) - 1, "%s", info.firmwareFile);
        _snprintf(outStatus->btDiagFirmwareConfigFile, sizeof(outStatus->btDiagFirmwareConfigFile) - 1, "%s", info.firmwareConfigFile);
        if (info.statusText[0] != '\0') {
            _snprintf(outStatus->btDiagStatusText, sizeof(outStatus->btDiagStatusText) - 1, "%s", info.statusText);
        } else if (!info.usbAttached) {
            _snprintf(outStatus->btDiagStatusText, sizeof(outStatus->btDiagStatusText) - 1, "NO ADAPTER");
        } else {
            _snprintf(outStatus->btDiagStatusText, sizeof(outStatus->btDiagStatusText) - 1,
                      info.hciReady ? "READY" : "INIT");
        }
        _snprintf(outStatus->btDiagReasonText, sizeof(outStatus->btDiagReasonText) - 1, "%s", info.reasonText);

        drv->GetConnectedTargetName(outStatus->connectedName, sizeof(outStatus->connectedName));
        drv->GetConnectedTargetMac(outStatus->connectedMac, sizeof(outStatus->connectedMac));

        u32 txSent = 0, txFail = 0, sRate = 0, bp = 0, crAvail = 0, crMax = 0;
        drv->GetStreamTelemetry(txSent, txFail, sRate, bp, crAvail, crMax);
        outStatus->a2dpPacketsSent     = txSent;
        outStatus->a2dpPacketsFailed   = txFail;
        outStatus->negotiatedSampleRate = sRate;
        outStatus->negotiatedBitpool   = bp;
        outStatus->aclCreditsAvailable = crAvail;
        outStatus->aclCreditsMax       = crMax;

        u32 usbdSt = 0;
        drv->GetLastError(usbdSt, outStatus->lastErrorText, sizeof(outStatus->lastErrorText));
        outStatus->lastUsbStatus = usbdSt;

        if (cap) {
            AudioCaptureStats st;
            cap->GetStats(st);
            outStatus->audioCaptureActive  = st.captureActive ? 1u : 0u;
            outStatus->audioCapturedFrames = st.capturedFrames;
            outStatus->audioDroppedFrames  = st.droppedFrames;
            u16 lLvl = 0, rLvl = 0;
            cap->GetLiveLevels(lLvl, rLvl);
            outStatus->levelLeft  = lLvl;
            outStatus->levelRight = rLvl;
        }

        AnyLinkConfig cfgSnap;
        memset(&cfgSnap, 0, sizeof(cfgSnap));
        if (g_cfgLockInit) {
            EnterCriticalSection(&g_cfgLock);
            cfgSnap = g_cfg;
            LeaveCriticalSection(&g_cfgLock);
        }
        outStatus->volumePercent    = cfgSnap.audioVolume;
        outStatus->muted            = cfgSnap.audioMuted ? 1u : 0u;
        outStatus->micVolumePercent = cfgSnap.micVolume;
        outStatus->micMuted         = cfgSnap.micMuted ? 1u : 0u;
        outStatus->audioProfileMode = static_cast<unsigned char>(drv->GetAudioProfileMode() & 1);
        outStatus->hfpActive        = drv->IsHfpActive() ? 1u : 0u;
        outStatus->scoConnected     = drv->IsScoConnected() ? 1u : 0u;
        outStatus->micLevel         = UsbAudio_IsMicReady()
                                        ? UsbAudio_GetMicLevel()
                                        : drv->GetMicLevel();
        _snprintf(outStatus->lastTargetMac, sizeof(outStatus->lastTargetMac) - 1, "%s", cfgSnap.lastDeviceAddress);

        BtDiscoveredDevice disc[kMaxBtScanDevices];
        int discCount = drv->GetDiscoveredDevices(disc, kMaxBtScanDevices);
        unsigned int outIdx = 0u;

        char bleConnMac[18] = {0};
        BleHogp_GetConnectedMac(bleConnMac);

        for (int i = 0; i < discCount && outIdx < ANYLINK_IPC_MAX_DEVICES; ++i) {
            AnyLinkIpcDevice& dst = outStatus->devices[outIdx++];
            _snprintf(dst.name, sizeof(dst.name) - 1, "%s", disc[i].name);
            _snprintf(dst.macStr, sizeof(dst.macStr) - 1, "%s", disc[i].macStr);
            memcpy(dst.bdAddr, disc[i].bdAddr, 6);
            dst.classOfDevice = disc[i].classOfDevice;
            dst.rssi          = disc[i].rssi;
            dst.isAudioDevice = disc[i].isAudioDevice ? 1u : 0u;
            dst.deviceKind    = ClassifyBtDeviceKind(disc[i].classOfDevice);
            dst.isConnected   = ((outStatus->connectedMac[0] != '\0' &&
                                  outStatus->connState != BT_CONN_IDLE &&
                                  outStatus->connState != BT_CONN_FAILED &&
                                  _stricmp(outStatus->connectedMac, disc[i].macStr) == 0) ||
                                 BtHid_IsMacConnected(disc[i].macStr) ||
                                 (bleConnMac[0] != '\0' && _stricmp(bleConnMac, disc[i].macStr) == 0)) ? 1u : 0u;
            for (int sv = 0; sv < cfgSnap.savedDeviceCount; ++sv) {
                if (_stricmp(cfgSnap.savedDevices[sv].macStr, disc[i].macStr) == 0) {
                    dst.isSaved = 1u;
                    break;
                }
            }
        }

        for (int sv = 0; sv < cfgSnap.savedDeviceCount && outIdx < ANYLINK_IPC_MAX_DEVICES; ++sv) {
            bool dup = false;
            for (unsigned int e = 0u; e < outIdx; ++e) {
                if (_stricmp(outStatus->devices[e].macStr, cfgSnap.savedDevices[sv].macStr) == 0) {
                    dup = true;
                    break;
                }
            }
            if (dup) continue;

            AnyLinkIpcDevice& dst = outStatus->devices[outIdx++];
            _snprintf(dst.name, sizeof(dst.name) - 1, "%s", cfgSnap.savedDevices[sv].name);
            _snprintf(dst.macStr, sizeof(dst.macStr) - 1, "%s", cfgSnap.savedDevices[sv].macStr);
            ParseBtMacString(cfgSnap.savedDevices[sv].macStr, dst.bdAddr);
            dst.classOfDevice = cfgSnap.savedDevices[sv].classOfDevice;
            dst.rssi          = 0;
            const u8 savedKind = (cfgSnap.savedDevices[sv].kind != BT_KIND_UNKNOWN)
                ? cfgSnap.savedDevices[sv].kind
                : ClassifyBtDeviceKind(cfgSnap.savedDevices[sv].classOfDevice);
            dst.deviceKind    = savedKind;
            dst.isAudioDevice = (savedKind == BT_KIND_AUDIO) ? 1u : 0u;
            dst.isSaved       = 1u;
            dst.isConnected   = ((outStatus->connectedMac[0] != '\0' &&
                                  outStatus->connState != BT_CONN_IDLE &&
                                  outStatus->connState != BT_CONN_FAILED &&
                                  _stricmp(outStatus->connectedMac, cfgSnap.savedDevices[sv].macStr) == 0) ||
                                 BtHid_IsMacConnected(cfgSnap.savedDevices[sv].macStr) ||
                                 (bleConnMac[0] != '\0' && _stricmp(bleConnMac, cfgSnap.savedDevices[sv].macStr) == 0)) ? 1u : 0u;
        }

        outStatus->deviceCount = outIdx;
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)outStatus;
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_StartScan() {
#ifdef _XBOX
    __try {
        if (InterlockedCompareExchange(&g_ipcReady, 0, 0) == 0 || !g_btDriverPtr) {
            return 0u;
        }
        return g_btDriverPtr->StartBluetoothScan() ? 1u : 0u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_StopScan() {
#ifdef _XBOX
    __try {
        if (InterlockedCompareExchange(&g_ipcReady, 0, 0) == 0 || !g_btDriverPtr) {
            return 0u;
        }
        g_btDriverPtr->StopBluetoothScan();
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_ConnectDevice(const char* macStr) {
#ifdef _XBOX
    __try {
        if (InterlockedCompareExchange(&g_ipcReady, 0, 0) == 0 ||
            !g_btDriverPtr || !macStr || !IsMemoryAddressValid(macStr)) {
            return 0u;
        }
        BtDiscoveredDevice dev;
        memset(&dev, 0, sizeof(dev));
        if (!ParseBtMacString(macStr, dev.bdAddr)) {
            return 0u;
        }
        _snprintf(dev.macStr, sizeof(dev.macStr) - 1, "%s", macStr);
        _snprintf(dev.name, sizeof(dev.name) - 1, "%s", macStr);
        dev.classOfDevice   = 0x240404u;
        dev.pageScanRepMode = 0x01u;
        dev.isAudioDevice   = true;

        bool foundInScan = false;
        BtDiscoveredDevice disc[kMaxBtScanDevices];
        int discCount = g_btDriverPtr->GetDiscoveredDevices(disc, kMaxBtScanDevices);
        for (int i = 0; i < discCount; ++i) {
            if (_stricmp(disc[i].macStr, macStr) == 0) {
                dev = disc[i];
                foundInScan = true;
                break;
            }
        }

        bool btAudioEnabled = true;
        if (g_cfgLockInit) {
            EnterCriticalSection(&g_cfgLock);
            btAudioEnabled = g_cfg.btAudioEnabled;
            for (int sv = 0; sv < g_cfg.savedDeviceCount; ++sv) {
                if (_stricmp(g_cfg.savedDevices[sv].macStr, dev.macStr) == 0) {
                    if (g_cfg.savedDevices[sv].name[0] != '\0' && strcmp(dev.name, dev.macStr) == 0) {
                        _snprintf(dev.name, sizeof(dev.name) - 1, "%s", g_cfg.savedDevices[sv].name);
                    }
                    if (!foundInScan && g_cfg.savedDevices[sv].classOfDevice != 0u) {
                        dev.classOfDevice = g_cfg.savedDevices[sv].classOfDevice;
                        const u32 major = (dev.classOfDevice >> 8) & 0x1Fu;
                        dev.isAudioDevice = (major != 0x05u);
                    }
                    if (g_cfg.savedDevices[sv].hasLinkKey) {
                        g_btDriverPtr->SetStoredLinkKey(dev.bdAddr, g_cfg.savedDevices[sv].linkKey);
                    }
                    break;
                }
            }
            const u8 devKind = ClassifyBtDeviceKind(dev.classOfDevice);
            const bool isPeriph = ((dev.classOfDevice >> 8) & 0x1Fu) == 0x05u ||
                                  (devKind >= BT_KIND_GAMEPAD && devKind <= BT_KIND_MOUSE);
            g_btDriverPtr->SetSavedDeviceMeta(dev.bdAddr, dev.name, dev.classOfDevice, devKind);
            if (!isPeriph) {
                _snprintf(g_cfg.lastDeviceAddress, sizeof(g_cfg.lastDeviceAddress) - 1, "%s", dev.macStr);
            }
            UpsertSavedDeviceLocked(dev.macStr, dev.name, dev.classOfDevice, NULL);
            LeaveCriticalSection(&g_cfgLock);
            InterlockedExchange(&g_saveConfigRequested, 1);
        }

        // Si el audio BT esta desactivado en config.ini (bt_audio_enabled=0),
        // rechazar emparejamientos de dispositivos de audio. Los mandos HID no
        // se ven afectados.
        if (dev.isAudioDevice && !btAudioEnabled) {
            LogInfo("[BT] Audio Bluetooth desactivado (bt_audio_enabled=0); conexion de audio rechazada.");
            return 0u;
        }

        InterlockedExchange(&g_manualAudioDisconnect, 0);
        InterlockedExchange(&g_autoConnectReset, 1);
        return g_btDriverPtr->StartConnectDevice(dev) ? 1u : 0u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)macStr;
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_DisconnectDevice() {
#ifdef _XBOX
    __try {
        if (InterlockedCompareExchange(&g_ipcReady, 0, 0) == 0 || !g_btDriverPtr) {
            return 0u;
        }
        InterlockedExchange(&g_manualAudioDisconnect, 1);
        g_btDriverPtr->DisconnectActiveDevice();
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetVolume(unsigned long volumePercent) {
#ifdef _XBOX
    __try {
        if (InterlockedCompareExchange(&g_ipcReady, 0, 0) == 0) {
            return 0u;
        }
        u8 vol = (volumePercent > 100u) ? 100u : static_cast<u8>(volumePercent);
        bool muted = false;
        if (g_cfgLockInit) {
            EnterCriticalSection(&g_cfgLock);
            g_cfg.audioVolume = vol;
            muted = g_cfg.audioMuted;
            if (g_pipelinePtr) {
                g_pipelinePtr->Configure(vol, muted, g_cfg.micVolume, g_cfg.micEnabled, g_cfg.micMuted);
            }
            LeaveCriticalSection(&g_cfgLock);
        }
        if (g_audioCapturePtr) {
            g_audioCapturePtr->SetVolumeAndMute(vol, muted);
        }
        InterlockedExchange(&g_saveConfigRequested, 1);
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)volumePercent;
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetMute(unsigned long muted) {
#ifdef _XBOX
    __try {
        if (InterlockedCompareExchange(&g_ipcReady, 0, 0) == 0) {
            return 0u;
        }
        bool isMuted = (muted != 0u);
        u8 vol = 40u;
        if (g_cfgLockInit) {
            EnterCriticalSection(&g_cfgLock);
            g_cfg.audioMuted = isMuted;
            vol = g_cfg.audioVolume;
            if (g_pipelinePtr) {
                g_pipelinePtr->Configure(vol, isMuted, g_cfg.micVolume, g_cfg.micEnabled, g_cfg.micMuted);
            }
            LeaveCriticalSection(&g_cfgLock);
        }
        if (g_audioCapturePtr) {
            g_audioCapturePtr->SetVolumeAndMute(vol, isMuted);
        }
        InterlockedExchange(&g_saveConfigRequested, 1);
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)muted;
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_StartTestTone440Hz(unsigned long enable) {
#ifdef _XBOX
    __try {
        if (InterlockedCompareExchange(&g_ipcReady, 0, 0) == 0 || !g_btDriverPtr) {
            return 0u;
        }
        g_btDriverPtr->SetTestToneEnabled(enable != 0u);
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)enable;
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SaveConfig() {
#ifdef _XBOX
    __try {
        if (InterlockedCompareExchange(&g_ipcReady, 0, 0) == 0) {
            return 0u;
        }
        InterlockedExchange(&g_saveConfigRequested, 1);
        // Escritura sincrona: el boton Guardar del Manager debe persistir
        // aunque el hilo monitor este ocupado o no haya dongle BT.
        if (!g_cfgLockInit) return 0u;
        AnyLinkConfig snap;
        EnterCriticalSection(&g_cfgLock);
        snap = g_cfg;
        LeaveCriticalSection(&g_cfgLock);
        InterlockedExchange(&g_saveConfigRequested, 0);
        InterlockedExchange(&g_cfgSaveLastChangeMs, 0);
        if (g_appsDir[0] == '\0') {
            ResolveAppsConfigDir(NULL, g_appsDir, sizeof(g_appsDir));
        }
        return SaveAnyLinkConfig(g_appsDir, snap) ? 1u : 0u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_ForgetSavedDevice() {
#ifdef _XBOX
    __try {
        if (InterlockedCompareExchange(&g_ipcReady, 0, 0) == 0) {
            return 0u;
        }
        if (g_btDriverPtr) {
            InterlockedExchange(&g_manualAudioDisconnect, 1);
            if (g_btDriverPtr->GetConnectionState() != 0) {
                g_btDriverPtr->DisconnectActiveDevice();
            }
            g_btDriverPtr->ClearStoredLinkKey();
        }
        if (g_cfgLockInit) {
            EnterCriticalSection(&g_cfgLock);
            g_cfg.lastDeviceAddress[0] = '\0';
            g_cfg.savedDeviceCount = 0;
            memset(g_cfg.savedDevices, 0, sizeof(g_cfg.savedDevices));
            AnyLinkConfig snap = g_cfg;
            LeaveCriticalSection(&g_cfgLock);
            if (g_appsDir[0] == '\0') {
                ResolveAppsConfigDir(NULL, g_appsDir, sizeof(g_appsDir));
            }
            SaveAnyLinkConfig(g_appsDir, snap);
        }
        LogInfo("[BT] Dispositivo guardado y Link Key borrados por completo.");
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_ForgetDeviceByMac(const char* macStr) {
#ifdef _XBOX
    __try {
        if (InterlockedCompareExchange(&g_ipcReady, 0, 0) == 0 ||
            !macStr || !IsMemoryAddressValid(macStr) || macStr[0] == '\0') {
            return 0u;
        }
        if (g_btDriverPtr) {
            char curMac[18] = {0};
            g_btDriverPtr->GetConnectedTargetMac(curMac, sizeof(curMac));
            if (curMac[0] != '\0' && _stricmp(curMac, macStr) == 0 &&
                g_btDriverPtr->GetConnectionState() != 0) {
                g_btDriverPtr->DisconnectActiveDevice();
            }
            u8 forgetAddr[6];
            if (ParseBtMacString(macStr, forgetAddr)) {
                g_btDriverPtr->ClearStoredLinkKeyFor(forgetAddr);
                g_btDriverPtr->ClearSavedDeviceMeta(forgetAddr);
            }
        }
        if (g_cfgLockInit) {
            EnterCriticalSection(&g_cfgLock);
            int writeIdx = 0;
            for (int i = 0; i < g_cfg.savedDeviceCount; ++i) {
                if (_stricmp(g_cfg.savedDevices[i].macStr, macStr) != 0) {
                    if (writeIdx != i) {
                        g_cfg.savedDevices[writeIdx] = g_cfg.savedDevices[i];
                    }
                    ++writeIdx;
                }
            }
            for (int i = writeIdx; i < kMaxSavedBtDevices; ++i) {
                memset(&g_cfg.savedDevices[i], 0, sizeof(g_cfg.savedDevices[i]));
            }
            g_cfg.savedDeviceCount = writeIdx;
            if (_stricmp(g_cfg.lastDeviceAddress, macStr) == 0) {
                if (writeIdx > 0) {
                    _snprintf(g_cfg.lastDeviceAddress, sizeof(g_cfg.lastDeviceAddress) - 1,
                              "%s", g_cfg.savedDevices[0].macStr);
                    g_cfg.lastDeviceAddress[sizeof(g_cfg.lastDeviceAddress) - 1] = '\0';
                } else {
                    g_cfg.lastDeviceAddress[0] = '\0';
                }
            }
            AnyLinkConfig snap = g_cfg;
            LeaveCriticalSection(&g_cfgLock);
            if (g_appsDir[0] == '\0') {
                ResolveAppsConfigDir(NULL, g_appsDir, sizeof(g_appsDir));
            }
            SaveAnyLinkConfig(g_appsDir, snap);
        }
        LogInfo("[BT] Dispositivo olvidado (%s) y config.ini actualizado.", macStr);
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)macStr;
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetAudioProfileMode(unsigned long mode) {
#ifdef _XBOX
    __try {
        if (InterlockedCompareExchange(&g_ipcReady, 0, 0) == 0) {
            return 0u;
        }
        u8 normalized = (mode == 1u) ? 1u : 0u;
        if (g_cfgLockInit) {
            EnterCriticalSection(&g_cfgLock);
            g_cfg.audioProfileMode = normalized;
            LeaveCriticalSection(&g_cfgLock);
            InterlockedExchange(&g_saveConfigRequested, 1);
        }
        if (g_btDriverPtr) {
            g_btDriverPtr->SetAudioProfileMode(static_cast<int>(normalized));
        }
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)mode;
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_GetWirelessStatus(struct AnyLinkWirelessStatus* outStatus) {
#ifdef _XBOX
    __try {
        if (!outStatus || !IsMemoryAddressValid(outStatus)) {
            return 0u;
        }
        memset(outStatus, 0, sizeof(AnyLinkWirelessStatus));
        outStatus->magic      = ANYLINK_IPC_MAGIC;
        outStatus->version    = ANYLINK_IPC_VERSION;
        outStatus->structSize = static_cast<unsigned int>(sizeof(AnyLinkWirelessStatus));

        AmpJackWirelessStatus ws;
        memset(&ws, 0, sizeof(ws));
        if (InterlockedCompareExchange(&g_ipcReady, 0, 0) == 0) {
            return 0u;
        }
        AmpJack_GetWirelessStatus(ws);

        outStatus->attached = (ws.attached != 0) ? 1u : 0u;
        outStatus->ready = (ws.state == XA_LINK_READY) ? 1u : 0u;
        outStatus->state = static_cast<unsigned char>(ws.state);
        outStatus->vendorId = ws.vendorId;
        outStatus->productId = ws.productId;
        outStatus->xaState = ws.xaState;
        outStatus->lastError = ws.lastError;
        outStatus->firmwareSize = ws.firmwareSize;
        outStatus->clients = ws.clients;
        outStatus->controllerCount = (ws.clients > 4u) ? 4u : static_cast<unsigned char>(ws.clients);
        if (ws.vendorId == 0u && (ws.attached || ws.state != ANYLINK_WLS_NOT_CONNECTED)) {
            outStatus->vendorId = 0x045Eu;
        }
        memcpy(outStatus->mac, ws.mac, 6);
        if (ws.firmwareFile[0]) {
            _snprintf(outStatus->firmwareFile, sizeof(outStatus->firmwareFile) - 1u, "%s", ws.firmwareFile);
            outStatus->firmwareFile[sizeof(outStatus->firmwareFile) - 1u] = '\0';
        }
        const char* stateText = "No conectado";
        switch (outStatus->state) {
            case ANYLINK_WLS_DETECTED:   stateText = "Detectado"; break;
            case ANYLINK_WLS_FW_MISSING: stateText = "Firmware faltante"; break;
            case ANYLINK_WLS_FW_ERROR:   stateText = "Error FW"; break;
            case ANYLINK_WLS_READY:      stateText = "Listo"; break;
            default:                     stateText = "No conectado"; break;
        }
        _snprintf(outStatus->stateText, sizeof(outStatus->stateText) - 1u, "%s", stateText);
        outStatus->stateText[sizeof(outStatus->stateText) - 1u] = '\0';
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)outStatus;
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_GetUsbEnetStatus(struct AnyLinkUsbEnetStatus* outStatus) {
#ifdef _XBOX
    __try {
        if (!outStatus || !IsMemoryAddressValid(outStatus)) return 0u;
        memset(outStatus, 0, sizeof(AnyLinkUsbEnetStatus));
        outStatus->magic      = ANYLINK_IPC_MAGIC;
        outStatus->version    = ANYLINK_IPC_VERSION;
        outStatus->structSize = static_cast<unsigned int>(sizeof(AnyLinkUsbEnetStatus));
        if (InterlockedCompareExchange(&g_ipcReady, 0, 0) == 0) return 0u;

        bool configured = false;
        if (g_cfgLockInit) {
            EnterCriticalSection(&g_cfgLock);
            configured = g_cfg.usbEthEnabled;
            LeaveCriticalSection(&g_cfgLock);
        }
        UsbEnet_SetConfigured(configured);

        UsbEnetRuntimeStatus st;
        memset(&st, 0, sizeof(st));
        UsbEnet_GetRuntimeStatus(st);
        outStatus->enabled = st.enabled;
        outStatus->configured = st.configured;
        outStatus->restartRequired = st.restartRequired;
        outStatus->attached = st.attached;
        outStatus->linkUp = st.linkUp;
        outStatus->fullDuplex = st.fullDuplex;
        outStatus->state = static_cast<unsigned char>(st.state);
        outStatus->speedMbps = st.speedMbps;
        outStatus->vendorId = st.vendorId;
        outStatus->productId = st.productId;
        outStatus->linkState = st.linkState;
        outStatus->rxBytes = st.rxBytes;
        outStatus->txBytes = st.txBytes;
        outStatus->rxPackets = st.rxPackets;
        outStatus->txPackets = st.txPackets;
        outStatus->errors = st.errors;
        outStatus->lastError = st.lastError;
        memcpy(outStatus->mac, st.mac, 6);
        _snprintf(outStatus->chipset, sizeof(outStatus->chipset) - 1u, "%s", st.chipset);
        _snprintf(outStatus->conflictFunction, sizeof(outStatus->conflictFunction) - 1u, "%s", st.conflictFunction);
        if (st.state == ANYLINK_ENET_HOOK_CONFLICT && st.conflictFunction[0]) {
            _snprintf(outStatus->stateText, sizeof(outStatus->stateText) - 1u,
                      "Conflicto de hook (%s)", st.conflictFunction);
        } else {
            _snprintf(outStatus->stateText, sizeof(outStatus->stateText) - 1u, "%s", st.stateText);
        }
        outStatus->stateText[sizeof(outStatus->stateText) - 1u] = '\0';
        outStatus->chipset[sizeof(outStatus->chipset) - 1u] = '\0';
        outStatus->conflictFunction[sizeof(outStatus->conflictFunction) - 1u] = '\0';
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)outStatus;
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetUsbEthEnabled(unsigned long enabled) {
#ifdef _XBOX
    __try {
        if (InterlockedCompareExchange(&g_ipcReady, 0, 0) == 0) return 0u;
        const bool on = (enabled != 0u);
        if (g_cfgLockInit) {
            EnterCriticalSection(&g_cfgLock);
            g_cfg.usbEthEnabled = on;
            LeaveCriticalSection(&g_cfgLock);
            InterlockedExchange(&g_saveConfigRequested, 1);
        }
        UsbEnet_SetConfigured(on); // se aplica en el proximo reinicio
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)enabled;
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_ReloadFirmware(
    const char* hintAppsDir, char* outFoundPath, unsigned long outSize) {
#ifdef _XBOX
    __try {
        if (InterlockedCompareExchange(&g_ipcReady, 0, 0) == 0) return 0u;
        if (outFoundPath && outSize > 0u) {
            if (!IsMemoryAddressValid(outFoundPath)) return 0u;
            outFoundPath[0] = '\0';
        }
        const char* safeHint = NULL;
        if (hintAppsDir && IsMemoryAddressValid(hintAppsDir) && hintAppsDir[0] != '\0') {
            safeHint = hintAppsDir;
        }
        if (!g_btDriverPtr) return 0u;
        return g_btDriverPtr->ReloadFirmware(safeHint, outFoundPath, static_cast<size_t>(outSize)) ? 1u : 0u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)hintAppsDir;
    (void)outFoundPath;
    (void)outSize;
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_GetUsbAudioStatus(struct AnyLinkUsbAudioStatus* outStatus) {
#ifdef _XBOX
    __try {
        if (!outStatus || !IsMemoryAddressValid(outStatus)) {
            return 0u;
        }
        memset(outStatus, 0, sizeof(AnyLinkUsbAudioStatus));
        outStatus->magic      = ANYLINK_IPC_MAGIC;
        outStatus->version    = ANYLINK_IPC_VERSION;
        outStatus->structSize = static_cast<unsigned int>(sizeof(AnyLinkUsbAudioStatus));

        UsbAudioRuntimeStatus st;
        UsbAudio_GetStatus(st);
        outStatus->attached      = st.attached ? 1u : 0u;
        outStatus->ready         = st.ready ? 1u : 0u;
        outStatus->streaming     = st.streaming ? 1u : 0u;
        outStatus->hasMic        = st.hasMic ? 1u : 0u;
        outStatus->enabled       = st.enabled ? 1u : 0u;
        outStatus->micReady      = st.micReady ? 1u : 0u;
        outStatus->micMonitor    = UsbAudio_IsMicMonitor() ? 1u : 0u;
        outStatus->micLevel      = st.micLevel;
        outStatus->channelMode   = UsbAudio_GetChannelMode();
        outStatus->outputMode    = UsbAudio_GetOutputMode();
        outStatus->volumePercent = UsbAudio_GetVolume();
        outStatus->muted         = UsbAudio_IsMuted() ? 1u : 0u;
        outStatus->channels      = st.channels;
        outStatus->bitDepth      = st.bitDepth;
        outStatus->vendorId      = st.vid;
        outStatus->productId     = st.pid;
        outStatus->sampleRate    = st.sampleRate;
        outStatus->maxPacket     = st.maxPacket;
        outStatus->ifNum         = st.ifNum;
        outStatus->altSetting    = st.altSetting;
        outStatus->epAddr        = st.epAddr;
        outStatus->packetsSent   = st.packetsSent;
        outStatus->underruns     = st.underruns;
        outStatus->overruns      = st.overruns;
        outStatus->lastStatus    = st.lastStatus;
        _snprintf(outStatus->deviceName, sizeof(outStatus->deviceName) - 1, "%s", st.deviceName);
        _snprintf(outStatus->lastErrorText, sizeof(outStatus->lastErrorText) - 1, "%s", st.lastError);
        outStatus->deviceName[sizeof(outStatus->deviceName) - 1] = '\0';
        outStatus->lastErrorText[sizeof(outStatus->lastErrorText) - 1] = '\0';
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)outStatus;
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetAudioOutputMode(unsigned long mode) {
#ifdef _XBOX
    __try {
        if (mode > 3u) return 0u;
        UsbAudio_SetOutputMode(static_cast<u8>(mode));
        if (g_cfgLockInit) {
            EnterCriticalSection(&g_cfgLock);
            g_cfg.audioOutputMode = static_cast<u8>(mode);
            LeaveCriticalSection(&g_cfgLock);
            InterlockedExchange(&g_saveConfigRequested, 1);
        }
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)mode;
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetUsbAudioVolume(unsigned long volumePercent) {
#ifdef _XBOX
    __try {
        if (volumePercent > 100u) volumePercent = 100u;
        UsbAudio_SetVolume(static_cast<u8>(volumePercent));
        if (g_cfgLockInit) {
            EnterCriticalSection(&g_cfgLock);
            g_cfg.usbVolume = static_cast<u8>(volumePercent);
            LeaveCriticalSection(&g_cfgLock);
            InterlockedExchange(&g_saveConfigRequested, 1);
        }
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)volumePercent;
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetUsbAudioMute(unsigned long muted) {
#ifdef _XBOX
    __try {
        UsbAudio_SetMute(muted != 0u);
        if (g_cfgLockInit) {
            EnterCriticalSection(&g_cfgLock);
            g_cfg.usbMuted = (muted != 0u);
            LeaveCriticalSection(&g_cfgLock);
            InterlockedExchange(&g_saveConfigRequested, 1);
        }
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)muted;
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_PrepareExit() {
#ifdef _XBOX
    __try {
        if (InterlockedCompareExchange(&g_ipcReady, 0, 0) == 0) {
            return 0u;
        }
        if (g_btDriverPtr) {
            g_btDriverPtr->SetTestToneEnabled(false);
            // Pause A2DP TX across title exit/load on both RGH and ABadAvatar
            // so rapid USB Bulk OUT & XAudio transitions cannot race image loading.
            g_btDriverPtr->PauseAudioForTitleExit(6000u);
        }
#if !ANYLINK_INCLUDE_USBDSEC
        // ABadAvatar + XeUnshackle: release the kernel MEC client while
        // XLaunchNewImage loads Aurora from USB (prevents black screen deadlock).
        // On RGH MEC remains registered cleanly without concurrent teardown races.
        if (g_audioCapturePtr && InterlockedCompareExchange(&g_safeModeActive, 0, 0) == 0 &&
            InterlockedCompareExchange(&g_cloudGamingModeActive, 0, 0) == 0) {
            g_audioCapturePtr->Shutdown();
            const DWORD resumeTick = AnyLink_NowMs() + 6200u;
            InterlockedExchange(&g_mecResumeAtTick, static_cast<LONG>(resumeTick ? resumeTick : 1u));
        }
        Sleep(250);
#else
        Sleep(120);
#endif
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetMicControl(unsigned long volumePercent, unsigned long muted) {
#ifdef _XBOX
    __try {
        u8 vol = (volumePercent > 100u) ? 100u : static_cast<u8>(volumePercent);
        const bool isMuted = (muted != 0u);
        bool micEnabled = true;
        if (g_cfgLockInit) {
            EnterCriticalSection(&g_cfgLock);
            g_cfg.micVolume = vol;
            g_cfg.micMuted = isMuted;
            micEnabled = g_cfg.micEnabled;
            LeaveCriticalSection(&g_cfgLock);
            InterlockedExchange(&g_saveConfigRequested, 1);
        }
        Config_SetMicControl(vol, micEnabled, isMuted);
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)volumePercent; (void)muted;
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_DisconnectControllerMac(const char* macStr) {
#ifdef _XBOX
    __try {
        if (!macStr || !IsMemoryAddressValid(macStr) || macStr[0] == '\0' || !g_btDriverPtr) {
            return 0u;
        }
        g_btDriverPtr->DisconnectControllerByMac(macStr);
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)macStr;
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetMicMonitor(unsigned long enabled) {
#ifdef _XBOX
    __try {
        UsbAudio_SetMicMonitor(enabled != 0u);
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)enabled;
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_SetUsbChannelMode(unsigned long mode) {
#ifdef _XBOX
    __try {
        if (mode > 5u) return 0u;
        UsbAudio_SetChannelMode(static_cast<u8>(mode));
        if (g_cfgLockInit) {
            EnterCriticalSection(&g_cfgLock);
            g_cfg.usbChannelMode = static_cast<u8>(mode);
            LeaveCriticalSection(&g_cfgLock);
            InterlockedExchange(&g_saveConfigRequested, 1);
        }
        return 1u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)mode;
    return 0u;
#endif
}

extern "C" unsigned long ANYLINK_IPC_CALL AnyLink360_StartChannelTest(unsigned long msPerChannel) {
#ifdef _XBOX
    __try {
        if (UsbAudio_IsUsbRouteEnabled()) {
            UsbAudio_StartChannelTest(static_cast<u32>(msPerChannel ? msPerChannel : 600u));
            return 1u;
        }
        if (g_btDriverPtr) {
            g_btDriverPtr->StartTestTone(static_cast<u32>(msPerChannel ? msPerChannel : 600u));
            return 1u;
        }
        return 0u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0u;
    }
#else
    (void)msPerChannel;
    return 0u;
#endif
}

#ifdef _XBOX
extern "C" BOOL WINAPI DllMain(HANDLE hModule, DWORD ulReason, LPVOID /*lpReserved*/) {
    if (ulReason == DLL_PROCESS_ATTACH) {
        HANDLE hThread = NULL;
        DWORD threadId = 0;
        ExCreateThread(
            &hThread,
            0x10000,
            &threadId,
            (PVOID)XapiThreadStartup,
            AnyLinkMonitorThread,
            hModule,
            0x02
        );
        if (hThread) {
            XSetThreadProcessor(hThread, 4);
            ResumeThread(hThread);
            CloseHandle(hThread);
        }
    } else if (ulReason == DLL_PROCESS_DETACH) {
        g_running = false;
        InterlockedExchange(&g_shuttingDown, 1);
        InterlockedExchange(&g_ipcReady, 0);
    }
    return TRUE;
}
#endif
