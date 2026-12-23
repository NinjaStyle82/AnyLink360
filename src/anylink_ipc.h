#pragma once

#ifdef __cplusplus
extern "C" {
#endif

static const unsigned int ANYLINK_IPC_MAGIC       = 0x414C3336u; // "AL36"
// Protocolo de IPC de AnyLink 360 v5.0.0. No cambiarlo sin
// revisar la ABI: un Manager antiguo debe poder seguir conectandose al plugin
// nuevo y viceversa (evita el falso "PLUGIN ON DISK - REBOOT CONSOLE").
// Protocolo 4.2: diagnostico de adaptador/firmware al final de AnyLinkIpcStatus.
// El plugin y el Manager se compilan juntos con este mismo encabezado.
static const unsigned int ANYLINK_IPC_VERSION     = 0x00050000u; // protocolo 5.0
static const unsigned int ANYLINK_IPC_MAX_DEVICES = 16u;

// Version real del release (independiente del protocolo IPC). El Manager la
// usa para comparar contra update.txt. Formato: MAJOR<<16 | MINOR<<8 | PATCH.
static const unsigned int ANYLINK_RELEASE_VERSION = 0x00050300u; // 5.3.0
static const char ANYLINK_RELEASE_VERSION_STR[] = "5.3.0";
#define ANYLINK_RELEASE_VERSION_TEXT "5.3.0"

// Variante de build reportada por el plugin activo.
static const unsigned int ANYLINK_BUILD_VARIANT_UNKNOWN = 0u;
static const unsigned int ANYLINK_BUILD_VARIANT_RGH     = 1u; // RGH/JTAG
static const unsigned int ANYLINK_BUILD_VARIANT_XE      = 2u; // XeUnshackle/ABadAvatar
static const unsigned int ANYLINK_BUILD_VARIANT_PEERPRESSURE = 3u; // Peer Pressure + pploader (experimental)

// Ordinales fijos exportados por AnyLink360.xex (XexGetProcedureAddress)
static const unsigned int ANYLINK_ORD_GET_VERSION           = 1u;
static const unsigned int ANYLINK_ORD_GET_STATUS            = 2u;
static const unsigned int ANYLINK_ORD_START_SCAN            = 3u;
static const unsigned int ANYLINK_ORD_STOP_SCAN             = 4u;
static const unsigned int ANYLINK_ORD_CONNECT_DEVICE        = 5u;
static const unsigned int ANYLINK_ORD_DISCONNECT_DEVICE     = 6u;
static const unsigned int ANYLINK_ORD_SET_VOLUME            = 7u;
static const unsigned int ANYLINK_ORD_SET_MUTE              = 8u;
static const unsigned int ANYLINK_ORD_START_TEST_TONE_440HZ = 9u;
static const unsigned int ANYLINK_ORD_SAVE_CONFIG           = 10u;
static const unsigned int ANYLINK_ORD_FORGET_SAVED_DEVICE   = 11u;
static const unsigned int ANYLINK_ORD_FORGET_DEVICE_BY_MAC  = 12u;
static const unsigned int ANYLINK_ORD_SET_AUDIO_PROFILE_MODE = 13u;
static const unsigned int ANYLINK_ORD_GET_USB_AUDIO_STATUS   = 14u;
static const unsigned int ANYLINK_ORD_SET_AUDIO_OUTPUT_MODE  = 15u;
static const unsigned int ANYLINK_ORD_SET_USB_AUDIO_VOLUME   = 16u;
static const unsigned int ANYLINK_ORD_SET_USB_AUDIO_MUTE     = 17u;
static const unsigned int ANYLINK_ORD_SET_USB_CHANNEL_MODE   = 18u;
static const unsigned int ANYLINK_ORD_START_CHANNEL_TEST     = 19u;
static const unsigned int ANYLINK_ORD_GET_HID_STATUS         = 20u;
static const unsigned int ANYLINK_ORD_SET_HID_OPTIONS        = 21u;
static const unsigned int ANYLINK_ORD_GET_CONFLICT_TEXT      = 22u;
static const unsigned int ANYLINK_ORD_SET_REMAP              = 23u;
static const unsigned int ANYLINK_ORD_RESET_REMAP            = 24u;
static const unsigned int ANYLINK_ORD_SAVE_REMAP             = 25u;
static const unsigned int ANYLINK_ORD_SET_LANGUAGE           = 26u;
static const unsigned int ANYLINK_ORD_SET_THEME              = 27u;
static const unsigned int ANYLINK_ORD_DISCONNECT_CONTROLLERS = 28u;
static const unsigned int ANYLINK_ORD_FACTORY_RESET          = 29u;
static const unsigned int ANYLINK_ORD_SET_REMAP_AXIS         = 30u;
static const unsigned int ANYLINK_ORD_SET_SWAP_AB            = 31u;
static const unsigned int ANYLINK_ORD_GET_REMAP_EXT          = 32u;
static const unsigned int ANYLINK_ORD_SET_MANAGER_ADVANCED   = 33u;
static const unsigned int ANYLINK_ORD_SET_KBM_ENABLED        = 34u;
static const unsigned int ANYLINK_ORD_SET_KBM_SENSITIVITY    = 35u;
static const unsigned int ANYLINK_ORD_SET_KBM_DEADZONE       = 36u;
static const unsigned int ANYLINK_ORD_SET_KBM_INVERT_Y       = 37u;
static const unsigned int ANYLINK_ORD_SET_KBM_KEY            = 38u;
static const unsigned int ANYLINK_ORD_SET_KBM_MOUSE          = 39u;
static const unsigned int ANYLINK_ORD_RESET_KBM              = 40u;
static const unsigned int ANYLINK_ORD_SET_MIC_MONITOR        = 41u;
static const unsigned int ANYLINK_ORD_PREPARE_EXIT           = 42u;
static const unsigned int ANYLINK_ORD_GET_TITLE_EXCEPTIONS   = 43u;
static const unsigned int ANYLINK_ORD_GET_SEEN_TITLES        = 44u;
static const unsigned int ANYLINK_ORD_SET_TITLE_EXCEPTION    = 45u;
static const unsigned int ANYLINK_ORD_REMOVE_TITLE_EXCEPTION = 46u;
static const unsigned int ANYLINK_ORD_GET_CURRENT_TITLE_ID   = 47u;
static const unsigned int ANYLINK_ORD_SET_GUIDE_SUPPRESS     = 48u;
static const unsigned int ANYLINK_ORD_SET_DS4_AUDIO          = 49u;
static const unsigned int ANYLINK_ORD_SET_LS_TO_DPAD         = 50u;
static const unsigned int ANYLINK_ORD_GET_LS_TO_DPAD         = 51u;
static const unsigned int ANYLINK_ORD_SET_VIBRATION_SCALE    = 52u;
static const unsigned int ANYLINK_ORD_GET_VIBRATION_SCALE    = 53u;
static const unsigned int ANYLINK_ORD_SET_IMPULSE_TRIGGERS   = 54u;
static const unsigned int ANYLINK_ORD_GET_IMPULSE_TRIGGERS   = 55u;
static const unsigned int ANYLINK_ORD_GET_RELEASE_VERSION    = 56u;
static const unsigned int ANYLINK_ORD_GET_BUILD_VARIANT      = 57u;
static const unsigned int ANYLINK_ORD_GET_PLUGIN_PATH        = 58u;
static const unsigned int ANYLINK_ORD_GET_KBM_PROFILES       = 59u;
static const unsigned int ANYLINK_ORD_SAVE_KBM_PROFILE       = 60u;
static const unsigned int ANYLINK_ORD_LOAD_KBM_PROFILE       = 61u;
static const unsigned int ANYLINK_ORD_DELETE_KBM_PROFILE     = 62u;
static const unsigned int ANYLINK_ORD_SET_KBM_PRESET         = 63u;
static const unsigned int ANYLINK_ORD_SET_KBM_SENSITIVITY_Y  = 64u;
static const unsigned int ANYLINK_ORD_SET_KBM_SMOOTHING      = 65u;
static const unsigned int ANYLINK_ORD_DUPLICATE_KBM_PROFILE  = 66u;
static const unsigned int ANYLINK_ORD_SET_MIC_CONTROL     = 67u;
static const unsigned int ANYLINK_ORD_DISCONNECT_CONTROLLER_MAC = 68u;
static const unsigned int ANYLINK_ORD_GET_WIRELESS_STATUS    = 69u;
static const unsigned int ANYLINK_ORD_GET_USB_ENET_STATUS    = 70u;
static const unsigned int ANYLINK_ORD_SET_USB_ETH_ENABLED    = 71u;
static const unsigned int ANYLINK_ORD_RELOAD_FIRMWARE        = 72u;
static const unsigned int ANYLINK_ORD_SET_GUITAR_MODE        = 73u;
static const unsigned int ANYLINK_ORD_SET_CLOUD_GAMING_MODE  = 74u;
static const unsigned int ANYLINK_ORD_GET_CLOUD_GAMING_MODE  = 75u;

#pragma pack(push, 4)

struct AnyLinkIpcDevice {
    char          name[64];
    char          macStr[18];
    unsigned char bdAddr[6];
    unsigned int  classOfDevice;
    signed char   rssi;
    unsigned char isAudioDevice;
    unsigned char isSaved;
    unsigned char isConnected;
    unsigned char deviceKind;   // 0 desconocido, 1 audio, 2 mando, 3 teclado, 4 raton
};

struct AnyLinkIpcStatus {
    unsigned int   magic;
    unsigned int   version;
    unsigned int   structSize;

    unsigned char  dongleConnected;
    unsigned char  hciReady;
    unsigned char  isScanning;
    unsigned char  audioCaptureActive;

    unsigned short vendorId;
    unsigned short productId;
    unsigned char  hciVersion;
    unsigned char  streamActive;
    unsigned char  testToneActive;
    unsigned char  muted;

    unsigned char  volumePercent;
    unsigned char  micVolumePercent;
    unsigned char  micMuted;
    unsigned char  audioProfileMode; // 0 = A2DP Estereo (48 kHz Juego), 1 = HFP/SCO Voz + Mic (8 kHz Chat)

    char           adapterName[64];
    char           hciVersionStr[24];
    char           adapterMac[18];
    char           pad1[2];

    unsigned int   connState;
    char           connectedName[64];
    char           connectedMac[18];
    char           pad2[2];
    char           lastTargetMac[18];
    char           pad3[2];

    unsigned int   negotiatedSampleRate;
    unsigned int   negotiatedBitpool;
    unsigned int   a2dpPacketsSent;
    unsigned int   a2dpPacketsFailed;
    unsigned int   aclCreditsAvailable;
    unsigned int   aclCreditsMax;

    unsigned short levelLeft;
    unsigned short levelRight;
    unsigned int   audioCapturedFrames;
    unsigned int   audioDroppedFrames;
    unsigned char  hfpActive;
    unsigned char  scoConnected;
    unsigned short micLevel; // 0..32767

    unsigned int   lastUsbStatus;
    char           lastErrorText[128];

    unsigned int   deviceCount;
    AnyLinkIpcDevice devices[16];

    // --- Diagnostico del adaptador Bluetooth (Fase 0, IPC 4.2) ---
    unsigned char  btDiagValid;
    unsigned char  btDiagDevClass;
    unsigned char  btDiagDevSubClass;
    unsigned char  btDiagDevProtocol;
    unsigned char  btDiagIfNum;
    unsigned char  btDiagAltSetting;
    unsigned char  btDiagMatchedBy;      // 1 clase, 2 allowlist, 3 dongle.ini
    unsigned char  btDiagFirmwareState;  // 0 no intentado, 1 no necesario, 2 cargado, 3 falta, 4 fallo
    unsigned char  btDiagIntrAddr;
    unsigned char  btDiagIntrInterval;
    unsigned char  btDiagBulkInAddr;
    unsigned char  btDiagBulkOutAddr;
    unsigned char  btDiagHasBulkIn;
    unsigned char  btDiagHasBulkOut;
    unsigned char  btDiagPreHciVersion;
    unsigned char  btDiagPreLmpVersion;
    unsigned char  btDiagPostHciVersion;
    unsigned char  btDiagPostLmpVersion;
    unsigned char  btDiagReserved0[2];

    unsigned short btDiagIntrMaxPkt;
    unsigned short btDiagBulkInMaxPkt;
    unsigned short btDiagBulkOutMaxPkt;
    unsigned short btDiagHciRevision;
    unsigned short btDiagManufacturerId;
    unsigned short btDiagLmpSubversion;
    unsigned short btDiagPreHciRevision;
    unsigned short btDiagPreManufacturerId;
    unsigned short btDiagPreLmpSubversion;
    unsigned short btDiagPostHciRevision;
    unsigned short btDiagPostManufacturerId;
    unsigned short btDiagPostLmpSubversion;

    unsigned int   btDiagQuirks;
    unsigned int   btDiagDropEvents;
    unsigned int   btDiagDropAcl;
    unsigned int   btDiagUsbErrors;

    char           btDiagFamily[24];
    char           btDiagFirmwareFile[64];
    char           btDiagFirmwareConfigFile[64];
    char           btDiagStatusText[96];
    char           btDiagReasonText[96];
};

// Estado real del Xbox Wireless Adapter (MT76 045E:02FE / 045E:02E6).
// Struct separado (ordinal 69) para no alterar la ABI de AnyLinkIpcStatus.
enum AnyLinkWirelessState {
    ANYLINK_WLS_NOT_CONNECTED = 0u,
    ANYLINK_WLS_DETECTED      = 1u,
    ANYLINK_WLS_FW_MISSING    = 2u,
    ANYLINK_WLS_FW_ERROR      = 3u,
    ANYLINK_WLS_READY         = 4u
};

struct AnyLinkWirelessStatus {
    unsigned int   magic;
    unsigned int   version;
    unsigned int   structSize;

    unsigned char  attached;       // reclamado por el driver (Match/AddDevice)
    unsigned char  ready;          // radio/firmware operativos
    unsigned char  state;          // AnyLinkWirelessState
    unsigned char  pairing;        // emparejamiento activo

    unsigned char  controllerCount;
    unsigned char  reserved[3];

    unsigned short vendorId;
    unsigned short productId;

    unsigned int   xaState;        // estado interno del modulo MT76
    int            lastError;
    unsigned int   firmwareSize;
    unsigned int   clients;
    unsigned int   rxCmd;
    unsigned int   rxWlan;

    char           stateText[32];
    char           firmwareFile[32];
    unsigned char  mac[6];
    unsigned char  pad[2];
};

// Estado de USB Ethernet (Fase E2). Struct separado, ordinal 70/71.
enum AnyLinkUsbEnetState {
    ANYLINK_ENET_DISABLED        = 0u,
    ANYLINK_ENET_UNSUPPORTED     = 1u, // kernel != 17559 / firmas no validas
    ANYLINK_ENET_HOOK_CONFLICT   = 2u,
    ANYLINK_ENET_WAITING_ADAPTER = 3u,
    ANYLINK_ENET_INITIALIZING    = 4u,
    ANYLINK_ENET_LINK_DOWN       = 5u,
    ANYLINK_ENET_CONNECTED       = 6u
};

struct AnyLinkUsbEnetStatus {
    unsigned int   magic;
    unsigned int   version;
    unsigned int   structSize;

    unsigned char  enabled;         // activo en este arranque
    unsigned char  configured;      // valor en config.ini
    unsigned char  restartRequired; // requiere reinicio
    unsigned char  attached;
    unsigned char  linkUp;
    unsigned char  fullDuplex;
    unsigned char  state;           // AnyLinkUsbEnetState
    unsigned char  speedMbps;       // 0, 10, 100, 255=1G

    unsigned short vendorId;
    unsigned short productId;
    unsigned int   linkState;
    unsigned int   rxBytes;
    unsigned int   txBytes;
    unsigned int   rxPackets;
    unsigned int   txPackets;
    unsigned int   errors;
    int            lastError;

    unsigned char  mac[6];
    unsigned char  pad[2];

    char           stateText[80];
    char           chipset[32];
    char           conflictFunction[32];
};

// Estado del audio USB (struct separado para no romper la ABI de AnyLinkIpcStatus).
struct AnyLinkUsbAudioStatus {
    unsigned int   magic;
    unsigned int   version;
    unsigned int   structSize;

    unsigned char  attached;
    unsigned char  ready;
    unsigned char  streaming;
    unsigned char  outputMode;     // 0 Auto/Both, 1 Solo BT, 2 Solo USB, 3 Off
    unsigned char  muted;
    unsigned char  volumePercent;
    unsigned char  channels;
    unsigned char  bitDepth;

    unsigned short vendorId;
    unsigned short productId;
    unsigned short sampleRate;
    unsigned short maxPacket;

    unsigned char  ifNum;
    unsigned char  altSetting;
    unsigned char  epAddr;
    unsigned char  hasMic;
    unsigned char  enabled;
    unsigned char  channelMode;    // 0 Auto, 1 Stereo, 2 3.1, 3 4.1, 4 5.1, 5 7.1
    unsigned char  micReady;
    unsigned char  micMonitor;
    unsigned short micLevel;       // 0..32767

    unsigned int   packetsSent;
    unsigned int   underruns;
    unsigned int   overruns;
    unsigned int   lastStatus;

    char           deviceName[64];
    char           lastErrorText[96];
};

// Un slot HID fisico (hasta 4 simultaneos: dongle + cable, etc.).
struct AnyLinkHidSlotInfo {
    unsigned char  attached;
    unsigned char  ready;
    unsigned char  kind;
    unsigned char  battery;
    unsigned char  brand;
    unsigned char  model;
    unsigned char  protocol;
    unsigned char  transport;
    unsigned short vid;
    unsigned short pid;
    unsigned short buttons;
    unsigned int   reports;
    char           name[32];
    // Datos en vivo por jugador (para el tester P1..P4 aunque XInput no
    // responda en ese puerto). Se anaden al final para no alterar el prefijo.
    unsigned char  leftTrigger;
    unsigned char  rightTrigger;
    unsigned char  hat;
    short          leftX;
    short          leftY;
    short          rightX;
    short          rightY;
};

// Estado HID (mandos/teclado/raton) y mando virtual. Struct separado.
struct AnyLinkHidStatus {
    unsigned int   magic;
    unsigned int   version;
    unsigned int   structSize;

    unsigned char  attached;
    unsigned char  ready;
    unsigned char  kind;          // 0 none, 1 mando, 2 teclado, 3 raton, 4 otro, 5 compuesto
    unsigned char  brand;         // HidBrand
    unsigned char  model;         // HidModel
    unsigned char  hidProtocol;   // HidProtocol
    unsigned char  transport;     // 1 USB, 2 BT, 3 dongle 2.4G
    unsigned char  ifNum;
    unsigned char  protocol;
    unsigned char  epAddr;
    unsigned char  interval;
    unsigned char  battery;       // 0..100, 255 = no reporta

    unsigned short vid;
    unsigned short pid;
    unsigned short maxPacket;
    unsigned short reportLen;
    unsigned short buttons;       // mascara XInput
    unsigned int   rawButtons;    // botones fisicos HID (bit0 = boton 1)
    unsigned char  leftTrigger;
    unsigned char  rightTrigger;
    unsigned char  hat;
    unsigned char  keyboardConnected;
    unsigned char  mouseConnected;
    unsigned char  lastKey;
    unsigned char  mouseButtons;

    short          leftX;
    short          leftY;
    short          rightX;
    short          rightY;
    short          mouseDx;
    short          mouseDy;

    unsigned int   reports;
    unsigned int   lastReportMs;
    unsigned int   generation;
    unsigned int   leftMotor;
    unsigned int   rightMotor;

    unsigned char  injectActive;
    unsigned char  injectUser;    // 0..3 o 255
    unsigned char  injectAvailable;
    unsigned char  conflicts;     // 1 = conflicto detectado
    unsigned char  options;       // bit0 HID, bit1 generico, bit2 teclado/raton, bit3 inyeccion, bit4 overlay
    unsigned char  language;      // 0 EN, 1 ES, 2 PT, 3 FR, 4 RU, 5 PL, 6 DE
    unsigned char  theme;         // 0 verde, 1 azul, 2 rojo, 3 naranja, 4 morado
    unsigned char  remap[17];     // destino -> boton fisico (0 auto, 255 off)

    char           name[48];
    char           lastErrorText[96];
    char           conflictText[160];

    // Multi-slot (v3.1.1). Se rellena al final para no romper el prefijo.
    unsigned char  deviceCount;
    unsigned char  gamepadCount;
    unsigned char  slotsUsed;
    unsigned char  reservedHid;
    AnyLinkHidSlotInfo slots[4];
    // Interfaz del Manager (0 = simple, 1 = avanzada). Se anade al final para
    // no alterar el prefijo existente.
    unsigned char  managerAdvanced;

    // Mapeador teclado/raton (kbm.ini).
    unsigned char  kbmEnabled;
    unsigned char  kbmSensitivity;
    unsigned char  kbmDeadzone;
    unsigned char  kbmInvertY;
    unsigned char  kbmActive;
    unsigned char  kbmLastKey;
    unsigned char  kbmLastMouse;
    unsigned char  kbmReserved;
    unsigned int   kbmKeySeq;
    unsigned int   kbmMouseSeq;
    unsigned char  kbmKeyMap[17];
    unsigned char  kbmMouseMap[12];
    // v5.0.0 Fase C: perfiles KBM por TitleID y controles de raton.
    unsigned char  kbmSensitivityY;
    unsigned char  kbmSmoothing;
    unsigned char  kbmPreset;
    unsigned char  kbmReserved2;
    unsigned int   kbmActiveTitleId;
};

#pragma pack(pop)

#ifdef _MSC_VER
#define ANYLINK_IPC_CALL __stdcall
#else
#define ANYLINK_IPC_CALL
#endif

// Configuracion extendida de remapeo (ejes + inversion A/B). Struct separado
// para no romper la ABI de AnyLinkHidStatus.
struct AnyLinkRemapExt {
    unsigned int  magic;
    unsigned int  version;
    unsigned int  swapAB;
    unsigned char axisSource[4];  // 0 auto, 1 LX, 2 LY, 3 RX, 4 RY, 5 LT, 6 RT
    unsigned char axisInvert[4];
    unsigned char guitarMode;     // 1 = XInput Guitar + stick izquierdo anulado
};

unsigned long ANYLINK_IPC_CALL AnyLink360_GetVersion();
unsigned long ANYLINK_IPC_CALL AnyLink360_GetStatus(struct AnyLinkIpcStatus* outStatus);
unsigned long ANYLINK_IPC_CALL AnyLink360_StartScan();
unsigned long ANYLINK_IPC_CALL AnyLink360_StopScan();
unsigned long ANYLINK_IPC_CALL AnyLink360_ConnectDevice(const char* macStr);
unsigned long ANYLINK_IPC_CALL AnyLink360_DisconnectDevice();
unsigned long ANYLINK_IPC_CALL AnyLink360_SetVolume(unsigned long volumePercent);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetMute(unsigned long muted);
unsigned long ANYLINK_IPC_CALL AnyLink360_StartTestTone440Hz(unsigned long enable);
unsigned long ANYLINK_IPC_CALL AnyLink360_SaveConfig();
unsigned long ANYLINK_IPC_CALL AnyLink360_ForgetSavedDevice();
unsigned long ANYLINK_IPC_CALL AnyLink360_ForgetDeviceByMac(const char* macStr);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetAudioProfileMode(unsigned long mode);
unsigned long ANYLINK_IPC_CALL AnyLink360_GetUsbAudioStatus(struct AnyLinkUsbAudioStatus* outStatus);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetAudioOutputMode(unsigned long mode);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetUsbAudioVolume(unsigned long volumePercent);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetUsbAudioMute(unsigned long muted);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetUsbChannelMode(unsigned long mode);
unsigned long ANYLINK_IPC_CALL AnyLink360_StartChannelTest(unsigned long msPerChannel);
unsigned long ANYLINK_IPC_CALL AnyLink360_GetHidStatus(struct AnyLinkHidStatus* outStatus);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetHidOptions(unsigned long mask);
unsigned long ANYLINK_IPC_CALL AnyLink360_GetConflictText(char* outText, unsigned long outSize);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetRemap(unsigned long target, unsigned long physicalButton);
unsigned long ANYLINK_IPC_CALL AnyLink360_ResetRemap();
unsigned long ANYLINK_IPC_CALL AnyLink360_SaveRemap();
unsigned long ANYLINK_IPC_CALL AnyLink360_SetLanguage(unsigned long language);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetTheme(unsigned long theme);
unsigned long ANYLINK_IPC_CALL AnyLink360_DisconnectControllers();
unsigned long ANYLINK_IPC_CALL AnyLink360_FactoryReset();
unsigned long ANYLINK_IPC_CALL AnyLink360_SetRemapAxis(unsigned long axis, unsigned long source, unsigned long invert);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetSwapAB(unsigned long enabled);
unsigned long ANYLINK_IPC_CALL AnyLink360_GetRemapExt(struct AnyLinkRemapExt* outExt);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetGuitarMode(unsigned long enabled);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetManagerAdvanced(unsigned long enabled);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetKbmEnabled(unsigned long enabled);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetKbmSensitivity(unsigned long value);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetKbmDeadzone(unsigned long value);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetKbmInvertY(unsigned long enabled);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetKbmKey(unsigned long action, unsigned long keyUsage);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetKbmMouse(unsigned long action, unsigned long button);
unsigned long ANYLINK_IPC_CALL AnyLink360_ResetKbm();
unsigned long ANYLINK_IPC_CALL AnyLink360_GetKbmProfiles(char* outText, unsigned long outSize);
unsigned long ANYLINK_IPC_CALL AnyLink360_SaveKbmProfile(unsigned long titleId, const char* name);
unsigned long ANYLINK_IPC_CALL AnyLink360_LoadKbmProfile(unsigned long titleId);
unsigned long ANYLINK_IPC_CALL AnyLink360_DeleteKbmProfile(unsigned long titleId);
unsigned long ANYLINK_IPC_CALL AnyLink360_DuplicateKbmProfile(unsigned long srcTitleId, unsigned long dstTitleId, const char* name);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetKbmPreset(unsigned long preset);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetKbmSensitivityY(unsigned long value);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetKbmSmoothing(unsigned long value);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetMicControl(unsigned long volumePercent, unsigned long muted);
unsigned long ANYLINK_IPC_CALL AnyLink360_DisconnectControllerMac(const char* macStr);

// Emulacion por titulo. Listas en texto: una linea "0xXXXXXXXX\n" por titulo.
unsigned long ANYLINK_IPC_CALL AnyLink360_GetTitleExceptions(char* outText, unsigned long outSize);
unsigned long ANYLINK_IPC_CALL AnyLink360_GetSeenTitles(char* outText, unsigned long outSize);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetTitleException(unsigned long titleId, unsigned long excluded);
unsigned long ANYLINK_IPC_CALL AnyLink360_RemoveTitleException(unsigned long titleId);
unsigned long ANYLINK_IPC_CALL AnyLink360_GetCurrentTitleId();
unsigned long ANYLINK_IPC_CALL AnyLink360_SetGuideSuppress(unsigned long suppress);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetDs4Audio(unsigned long enabled);
unsigned long ANYLINK_IPC_CALL AnyLink360_SetLsToDpad(unsigned long enabled);
unsigned long ANYLINK_IPC_CALL AnyLink360_GetLsToDpad();
unsigned long ANYLINK_IPC_CALL AnyLink360_SetVibrationScale(unsigned long percent);
unsigned long ANYLINK_IPC_CALL AnyLink360_GetVibrationScale();
unsigned long ANYLINK_IPC_CALL AnyLink360_SetImpulseTriggers(unsigned long enabled);
unsigned long ANYLINK_IPC_CALL AnyLink360_GetImpulseTriggers();

// Version del release, variante de build y ruta real del plugin cargado.
// GetPluginPath devuelve la longitud escrita (0 si no se pudo obtener).
unsigned long ANYLINK_IPC_CALL AnyLink360_GetReleaseVersion();
unsigned long ANYLINK_IPC_CALL AnyLink360_GetBuildVariant();
unsigned long ANYLINK_IPC_CALL AnyLink360_GetPluginPath(char* outPath, unsigned long outSize);
unsigned long ANYLINK_IPC_CALL AnyLink360_ReloadFirmware(const char* hintAppsDir, char* outFoundPath, unsigned long outSize);

#ifdef __cplusplus
}
#endif
