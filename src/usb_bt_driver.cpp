#include "usb_bt_driver.h"
#include "audio_capture.h"
#include "bt_hid.h"
#include "bt_stack.h"
#include "logger.h"
#include "lang.h"
#include "sbc_encoder.h"
#include "usb_audio.h"
#include "usb_hid.h"
#include "usb_filter.h"
#include "hid_parse.h"
#include "ble_hogp.h"
#include "ble_link.h"
#include "xbox_hooks.h"
#include "ampjack_bridge.h"

#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#ifdef _XBOX

typedef LONG NTSTATUS;
#ifndef STATUS_SUCCESS
#define STATUS_SUCCESS ((NTSTATUS)0x00000000L)
#endif
#ifndef STATUS_UNSUCCESSFUL
#define STATUS_UNSUCCESSFUL ((NTSTATUS)0xC0000001L)
#endif
#ifndef NT_SUCCESS
#define NT_SUCCESS(Status) (((NTSTATUS)(Status)) >= 0)
#endif

// Kernels retail con ABI USBD/XAM estable (RGH, JTAG, cualquier metodo).
static bool IsSupportedKernelBuild(unsigned short build) {
    switch (build) {
        case 17559: case 17511: case 17489: case 17349: case 17150: case 16747:
        case 16537: case 16202: case 15574: case 14719: case 14699:
        case 13604: case 13599: case 12611:
            return true;
        default:
            return false;
    }
}

// Ordinals verificados en xboxkrnl.lib (SDK 2.0.21256.0)
static const u32 ORD_USBD_ADD_DEVICE_COMPLETE      = 740u;
static const u32 ORD_USBD_CANCEL_ASYNC_TRANSFER    = 741u;
static const u32 ORD_USBD_GET_DEVICE_SPEED         = 742u;
static const u32 ORD_USBD_GET_ENDPOINT_DESCRIPTOR  = 744u;
static const u32 ORD_USBD_OPEN_DEFAULT_ENDPOINT    = 746u;
static const u32 ORD_USBD_OPEN_ENDPOINT            = 747u;
static const u32 ORD_USBD_QUEUE_ASYNC_TRANSFER     = 748u;
static const u32 ORD_USBD_QUEUE_CLOSE_DEFAULT_EP   = 749u;
static const u32 ORD_USBD_QUEUE_CLOSE_ENDPOINT     = 750u;
static const u32 ORD_USBD_REMOVE_DEVICE_COMPLETE   = 751u;
static const u32 ORD_USBD_REGISTER_DRIVER_OBJECT   = 755u;
static const u32 ORD_USBD_UNREGISTER_DRIVER_OBJECT = 756u;
static const u32 ORD_USBD_RESET_DEVICE             = 758u;
static const u32 ORD_USBD_GET_DEVICE_DESCRIPTOR    = 759u;
static const u32 ORD_USBD_GET_ROOT_HUB_DEVICE_NODE = 880u;
static const u32 ORD_USBD_GET_PORT_DEVICE_NODE     = 881u;
static const u32 ORD_KE_INIT_DPC                   = 0x6Fu;
static const u32 ORD_KE_INSERT_DPC                 = 0x7Bu;

// Clases y tipos USB
static const u8  USB_CLASS_MASS_STORAGE            = 0x08u;
static const int USB_EP_TYPE_CONTROL               = 0x00;
static const int USB_EP_TYPE_BULK                  = 0x02;
static const int USB_EP_TYPE_INTERRUPT             = 0x03;
static const int USB_DIR_OUT                       = 0x00;
static const int USB_DIR_IN                        = 0x01;

// Opcodes HCI Bluetooth (host-order; enviados en wire como Little-Endian)
static const u16 HCI_OP_INQUIRY_REQ                = 0x0401u;
static const u16 HCI_OP_INQUIRY_CANCEL_REQ         = 0x0402u;
static const u16 HCI_OP_REMOTE_NAME_REQ            = 0x0419u;
static const u16 HCI_OP_REMOTE_NAME_CANCEL         = 0x041Au;
static const u16 HCI_OP_SET_EVENT_MASK             = 0x0C01u;
static const u16 HCI_OP_RESET_CTRL                 = 0x0C03u;
static const u16 HCI_OP_SET_EVENT_FILTER           = 0x0C05u;
static const u16 HCI_OP_WRITE_INQUIRY_MODE         = 0x0C45u;
static const u16 HCI_OP_READ_LOCAL_VER             = 0x1001u;
static const u16 HCI_OP_READ_BD_ADDR_CTRL          = 0x1009u;
static const u16 HCI_OP_RTL_READ_ROM_VER           = 0xFC6Du;

// Eventos HCI
static const u8  HCI_EVT_INQUIRY_COMPLETE          = 0x01u;
static const u8  HCI_EVT_INQUIRY_RESULT            = 0x02u;
static const u8  HCI_EVT_REMOTE_NAME_COMPLETE      = 0x07u;
static const u8  HCI_EVT_COMMAND_COMPLETE          = 0x0Eu;
static const u8  HCI_EVT_COMMAND_STATUS            = 0x0Fu;
static const u8  HCI_EVT_INQUIRY_RESULT_RSSI       = 0x22u;
static const u8  HCI_EVT_EXT_INQUIRY_RESULT        = 0x2Fu;

typedef struct _XBOX_KRNL_VERSION_BT {
    WORD Major;
    WORD Minor;
    WORD Build;
    WORD Qfe;
} XBOX_KRNL_VERSION_BT, *PXBOX_KRNL_VERSION_BT;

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
    extern PXBOX_KRNL_VERSION_BT XboxKrnlVersion;
}

#pragma pack(push, 1)
struct UsbDeviceDescriptor {
    u8  bLength;
    u8  bDescriptorType;
    u16 bcdUSB;
    u8  bDeviceClass;
    u8  bDeviceSubClass;
    u8  bDeviceProtocol;
    u8  bMaxPacketSize0;
    u16 idVendor;
    u16 idProduct;
    u16 bcdDevice;
    u8  iManufacturer;
    u8  iProduct;
    u8  iSerialNumber;
    u8  bNumConfigurations;
};

struct UsbInterfaceDescriptor {
    u8  bLength;
    u8  bDescriptorType;
    u8  bInterfaceNumber;
    u8  bAlternateSetting;
    u8  bNumEndpoints;
    u8  bInterfaceClass;
    u8  bInterfaceSubClass;
    u8  bInterfaceProtocol;
    u8  iInterface;
};

struct UsbEndpointDescriptor {
    u8  bLength;
    u8  bDescriptorType;
    u8  bEndpointAddress;
    u8  bmAttributes;
    u16 wMaxPacketSize;
    u8  bInterval;
};

struct UsbSetupPacket {
    u8  bmRequestType;
    u8  bRequest;
    u16 wValue;   // Wire Little-Endian via BT_LE16()
    u16 wIndex;   // Wire Little-Endian via BT_LE16()
    u16 wLength;  // Wire Little-Endian via BT_LE16()
};
#pragma pack(pop)

// ABI exacta del kernel Xbox 360 (Retail 17559 USBD)
struct UsbDriverObject17559 {
    u32  links[2];
    u32  reserved;
    void (*AddDevice)(void* device);
    void (*RemoveDevice)(void* device);
    u32  (*MatchDevice)(const u8* candidateDesc, const UsbDeviceDescriptor* devDesc,
                        const UsbDriverObject17559* driver);
    void* optionalEvent;
};

struct UsbTrb {
    u32   endpoint;
    u32   callback;
    u32   savedEndpoint;
    u8    padding[4];
    u8    flags;
    u8    controllerIndex;
    u8    pad2;
    u8    endpointIndex;
    void* buffer;
    u32   length;
};

struct UsbControlTrb {
    UsbTrb         trb;
    u8             pad[4];
    UsbSetupPacket packet;
};

// Validación estática de offsets PowerPC en tiempo de compilación (C++03)
typedef char assert_drv_size[(sizeof(UsbDriverObject17559) == 0x1Cu) ? 1 : -1];
typedef char assert_drv_add[(offsetof(UsbDriverObject17559, AddDevice) == 0x0Cu) ? 1 : -1];
typedef char assert_drv_rem[(offsetof(UsbDriverObject17559, RemoveDevice) == 0x10u) ? 1 : -1];
typedef char assert_drv_match[(offsetof(UsbDriverObject17559, MatchDevice) == 0x14u) ? 1 : -1];
typedef char assert_trb_size[(sizeof(UsbTrb) == 0x1Cu) ? 1 : -1];
typedef char assert_ctrl_size[(sizeof(UsbControlTrb) == 0x28u) ? 1 : -1];
typedef char assert_ctrl_pkt[(offsetof(UsbControlTrb, packet) == 0x20u) ? 1 : -1];

typedef const UsbDeviceDescriptor*   (*UsbdGetDeviceDescriptor_fn)(void* devHandle);
typedef const UsbEndpointDescriptor* (*UsbdGetEndpointDescriptor_fn)(void* devHandle, int index, int xferType, int dir);
typedef NTSTATUS (*UsbdAddDeviceComplete_fn)(void* devHandle, NTSTATUS status);
typedef NTSTATUS (*UsbdRemoveDeviceComplete_fn)(void* devHandle);
typedef NTSTATUS (*UsbdOpenDefaultEndpoint_fn)(void* devHandle, u32* outEp);
typedef NTSTATUS (*UsbdOpenEndpoint_fn)(void* devHandle, int xferType, int epAddr,
                                        int maxPktSize, int interval, u32* outEp);
typedef void     (*UsbdQueueAsyncTransfer_fn)(void* devHandle, void* trb);
typedef NTSTATUS (*UsbdCancelAsyncTransfer_fn)(void* trb);
typedef void     (*UsbdQueueCloseDefaultEp_fn)(void* devHandle, void* closeTrb);
typedef void     (*UsbdQueueCloseEndpoint_fn)(void* devHandle, void* closeTrb);
typedef void     (*UsbdRegisterDriverObject_fn)(UsbDriverObject17559* drv);
typedef void     (*UsbdUnregisterDriverObject_fn)(UsbDriverObject17559* drv);
typedef int      (*UsbdGetDeviceSpeed_fn)(void* devHandle);
typedef NTSTATUS (*UsbdResetDevice_fn)(void* devHandle);
typedef void*    (*UsbdGetRootHubDeviceNode_fn)(u32 controllerIndex);
typedef void*    (*UsbdGetPortDeviceNode_fn)(void* hubNode, u32 portIndex);

enum UsbInternalStage {
    USB_STAGE_NONE = 0,
    USB_STAGE_SET_CONFIG,
    USB_STAGE_HCI_INIT,
    USB_STAGE_READY,
    USB_STAGE_ERROR,
    USB_STAGE_REMOVING
};

 // Con dos o mas enlaces ACL activos el dongle emite rafagas de eventos HCI
 // (Number of Completed Packets por handle, SSP, AVRCP...). El anillo de 32
 // podia desbordar mientras el worker codificaba audio, perdiendo completados
 // y descuadrando los creditos ACL. 64 da margen.
 static const int    kHciEvtRingCap   = 64;
 static const size_t kHciEvtMaxBytes  = 260u;
 static const size_t kHciEvtAccumCap  = 300u;
 static const int    kAclRxRingCap    = 128;
 static const size_t kAclMaxBytes     = 768u;

struct HciEvtSlot {
    u16 len;
    u8  data[kHciEvtMaxBytes];
};

struct AclRxSlot {
    u16 len;
    u8  data[kAclMaxBytes];
};

namespace {

static const int kPcmStageCap = 8192;

struct DriverGlobalState {
    // Punteros USBD resueltos dinámicamente de xboxkrnl.exe
    UsbdGetDeviceDescriptor_fn    p_GetDeviceDescriptor;
    UsbdGetEndpointDescriptor_fn  p_GetEndpointDescriptor;
    UsbdAddDeviceComplete_fn      p_AddDeviceComplete;
    UsbdRemoveDeviceComplete_fn   p_RemoveDeviceComplete;
    UsbdOpenDefaultEndpoint_fn    p_OpenDefaultEndpoint;
    UsbdOpenEndpoint_fn           p_OpenEndpoint;
    UsbdQueueAsyncTransfer_fn     p_QueueAsyncTransfer;
    UsbdCancelAsyncTransfer_fn    p_CancelAsyncTransfer;
    UsbdQueueCloseDefaultEp_fn    p_CloseDefaultEndpoint;
    UsbdQueueCloseEndpoint_fn     p_CloseEndpoint;
    UsbdRegisterDriverObject_fn   p_RegisterDriverObject;
    UsbdUnregisterDriverObject_fn p_UnregisterDriverObject;
    UsbdGetDeviceSpeed_fn         p_GetDeviceSpeed;
    UsbdResetDevice_fn            p_ResetDevice;
    UsbdGetRootHubDeviceNode_fn   p_GetRootHubDeviceNode;
    UsbdGetPortDeviceNode_fn      p_GetPortDeviceNode;

    // Objeto de driver estático registrado en la lista enlazada de USBD
    UsbDriverObject17559 driverObj;
    volatile LONG        driverRegistered;
    volatile LONG        coldBootRetryDone;
    volatile LONG        deviceAttachLock;
    volatile LONG        attachedViaColdBoot;
    volatile LONG        coldBootWorkerProbeDone;
    volatile LONG        coldBootSecondRetryDone;
    volatile LONG        coldBootProbeActive;
    volatile LONG        coldBootResetIssued;
    u8                   coldCtrl;
    u8                   coldPort;
    volatile LONG        coldPortValid;
    volatile LONG        coldPortResetDone;
    u8                   learnedCtrl;
    u8                   learnedPort;
    volatile LONG        learnedPortValid;
    volatile LONG        audioMatchVidPid[4]; // Lock-free pending UAC1 USB audio (vid<<16|pid) table
    volatile LONG        hidObsPending;     // Hay una observacion HID pendiente de log
    u16                  hidObsVid;
    u16                  hidObsPid;
    u8                   hidObsSub;
    u8                   hidObsProto;
    volatile LONG        xinObsSig;         // Firma VID/PID ya anotada (anti-spam)
    volatile LONG        xinObsPending;     // Dispositivo Xbox nativo visto (rechazado, solo log)
    u16                  xinObsVid;
    u16                  xinObsPid;
    u8                   xinObsDevClass;
    u8                   xinObsDevSub;
    u8                   xinObsDevProto;
    volatile LONG        ohciRescanDone;    // Re-enumeración OHCI segura ya aplicada
    DWORD                nextColdProbeMs;   // Próximo re-escaneo periódico (no invasivo)
    void*                forceDetachDevice; // dispositivo a soltar si el reset USB no re-enumera
    DWORD                forceDetachAtMs;   // instante a partir del cual forzar el cierre
    LONG                 coldProbeAttempts; // Nº de re-escaneos realizados
    DWORD                workerStartTicks;
    // Guard de arranque: durante el logo de Xbox no se inicializa HCI ni se
    // resetean puertos USB. Evita cuelgues con auriculares BT ya encendidos.
    volatile LONG        bootGuardEnabled;
    volatile LONG        bootGuardReady;
    volatile LONG        bootGuardLogged;
    volatile LONG        bootWaitLogged;
    volatile LONG        bootAutoRescanDone;
    DWORD                bootGuardUntilMs;

    // Estado del dispositivo USB activo y bloques TRB (alineados a 128B: cache line L2 PowerPC)
    void*         device;
    u32           bulkInHandle;
    u32           bulkOutHandle;
    u32           bulkTxSlot;

    __declspec(align(128)) UsbControlTrb ctrlTrb;
    __declspec(align(128)) UsbTrb        intrTrb;
    __declspec(align(128)) UsbTrb        bulkInTrb;
    __declspec(align(128)) UsbTrb        bulkOutTrb0;
    __declspec(align(128)) UsbTrb        bulkOutTrb1;
    __declspec(align(128)) UsbTrb        closeTrb;

    // Buffers DMA alineados y acolchados a linea de cache L2 PowerPC (128 bytes)
    // para impedir false-sharing entre DMA USB (Bulk IN/OUT, Intr IN, EP0) y CPU.
    __declspec(align(128)) u8 cmdBuf[384];
    __declspec(align(128)) u8 intrRxChunk[128];
    __declspec(align(128)) u8 bulkRxBuf[512];
    __declspec(align(128)) u8 bulkTxBuf[2][896]; // 7 * 128B por slot; cubre ACL 640B + cabecera HCI

    // Reensamblador estricto EP 0x83 (DPC) y cola SPSC hacia hilo pasivo
    __declspec(align(128)) u8 evtAccum[kHciEvtAccumCap];
    size_t        evtAccumLen;
    HciEvtSlot    evtRing[kHciEvtRingCap];
    volatile LONG evtProd;
    volatile LONG evtCons;
    volatile LONG evtDropped;

    // Cola SPSC Bulk IN ACL (DPC -> hilo pasivo)
    AclRxSlot     aclRing[kAclRxRingCap];
    volatile LONG aclProd;
    volatile LONG aclCons;

    // Flags atómicos DPC <-> hilo pasivo
    volatile LONG stage;
    volatile LONG lastUsbError;
    volatile LONG lastBulkError;
    volatile LONG bulkErrorPending;
    volatile LONG ctrlPending;
    volatile LONG ctrlStatus;
    volatile LONG intrArmed;
    volatile LONG intrDepth;
    volatile LONG intrAgain;
    volatile LONG intrArmPosted;
    volatile LONG consecutiveIntrErrors;
    volatile LONG bulkInArmed;
    volatile LONG bulkInArmPosted;
    volatile LONG consecutiveBulkInErrors;
    volatile LONG bulkInDepth;
    volatile LONG bulkInAgain;
    volatile LONG bulkOutPending;
    volatile LONG bulkOutSlotBusy[2];
    volatile LONG bulkOutStatus;
    volatile LONG removing;
    volatile LONG removeCloseStarted;
    volatile LONG shuttingDown;
    volatile LONG workerRunning;
    volatile LONG attachLogPending;
    volatile LONG detachLogPending;
    volatile LONG errorLogPending;
    volatile LONG adapterChangedForUi;
    volatile LONG rejectedMsOrStorageCount;
    volatile LONG matchedVidPid;

    // Estado Bluetooth, escaneo y conexión Fase 2.3
    CRITICAL_SECTION   lock;
    bool               lockInit;
    CRITICAL_SECTION   aclTxLock;
    bool               aclTxLockInit;
    HANDLE             workerThread;
    volatile LONG      scanRequested;
    volatile LONG      scanCancelRequested;
    volatile LONG      scanning;
    volatile LONG      lastInquiryTimedOut;
    volatile LONG      recoverRequested;
    volatile LONG      hciInitRetries;
    volatile LONG      hciResetRecoveryDone;
    volatile LONG      bulkOutFailStreak;
    DWORD              lastRecoverTick;
    volatile LONG      connectRequested;
    volatile LONG      disconnectRequested;
    volatile LONG      disconnectPadsRequested;
    volatile LONG      profileModeRequested;
    volatile LONG      pendingProfileMode;
    BtDiscoveredDevice pendingConnectTarget;
    volatile LONG      pendingConnectManual;
    BtStack            btStack;
    AudioCapture*      audioCapture;
    SbcEncoder         sbcEncoder;
    bool               sbcConfiguredForStream;
    u32                a2dpTxFailStreak;
    bool               a2dpTxErrorNotified;
    short              pcmStage[kPcmStageCap];
    int                pcmStageShorts;
    DWORD              lastA2dpTickMs;
    u32                a2dpPktsSent;
    u32                a2dpPktsFailed;
    DWORD              a2dpStreamStartMs;
    LONGLONG           a2dpPerfFreq;
    LONGLONG           a2dpStreamStartQpc;
    LONGLONG           a2dpNextSendQpc;
    LONGLONG           a2dpEncQpcTotal;
    LONGLONG           a2dpUsbQpcTotal;
    u32                a2dpCredStalls;
    u32                a2dpPcmStalls;
    u32                a2dpLatencyTrims;
    u32                a2dpYieldStreak;
    u16                a2dpPeakPcm;
    u32                resamplePhase;
    short              resamplePrevL;
    short              resamplePrevR;
    volatile LONG      testToneRemainingSamples;
    volatile LONG      testToneContinuous;
    volatile LONG      audioExitPauseUntilMs;
    HANDLE*            pExecModule;
    HANDLE             lastExecModule;
    u32                testTonePhase;
    volatile LONG      lastBulkOutUsbdStatus;
    bool               pcmCheckLogged;
    char               lastErrorText[128];
    char               appsDir[260];   // ruta Apps\AnyLink 360 (para firmware\)

    BtAdapterInfo      adapterInfo;
    BtDiscoveredDevice discovered[kMaxBtScanDevices];
    volatile LONG      discoveredCount;
};

static DriverGlobalState g_drv;

// Opt-in: por defecto NO se resetean puertos OHCI (protege Wi-Fi, HDD y
// cualquier otro USB conectado). Solo se activa con bt_ohci_rescan=1.
static volatile LONG g_ohciRescanEnabled = 0;
static volatile LONG g_audioLowLatency = 0;
static bool          g_preInitBleEnabled = false;
static u8            g_preInitAudioQuality = 1u;
static u8            g_preInitColdCtrl = 0xFFu;
static u8            g_preInitColdPort = 0xFFu;

static void FormatBtMac(const u8 bdAddr[6], char outMac[18]) {
    _snprintf(outMac, 18, "%02X:%02X:%02X:%02X:%02X:%02X",
              static_cast<unsigned>(bdAddr[5]),
              static_cast<unsigned>(bdAddr[4]),
              static_cast<unsigned>(bdAddr[3]),
              static_cast<unsigned>(bdAddr[2]),
              static_cast<unsigned>(bdAddr[1]),
              static_cast<unsigned>(bdAddr[0]));
    outMac[17] = '\0';
}

static const char* HciVersionToString(u8 hciVer) {
    switch (hciVer) {
        case 0x00: return "1.0b";
        case 0x01: return "1.1";
        case 0x02: return "1.2";
        case 0x03: return "2.0+EDR";
        case 0x04: return "2.1+EDR";
        case 0x05: return "3.0+HS";
        case 0x06: return "4.0";
        case 0x07: return "4.1";
        case 0x08: return "4.2";
        case 0x09: return "5.0";
        case 0x0A: return "5.1";
        case 0x0B: return "5.2";
        case 0x0C: return "5.3";
        case 0x0D: return "5.4";
        case 0x0E: return "6.0";
        default:   return "Desconocida";
    }
}

static bool IsAudioClassOfDevice(u32 cod) {
    // Bit 21 (Major Service Class: Audio = 0x200000) o Major Device Class = 0x04 (Audio/Video)
    const bool audioService = (cod & 0x200000u) != 0;
    const u32 majorDevClass = (cod >> 8) & 0x1Fu;
    return audioService || (majorDevClass == 0x04u);
}

static void SanitizeAsciiName(const u8* raw, int rawLen, char* dst, int dstCap) {
    if (!dst || dstCap <= 0) return;
    int outIdx = 0;
    for (int i = 0; i < rawLen && outIdx < dstCap - 1; ++i) {
        u8 ch = raw[i];
        if (ch == 0) break;
        if (ch >= 0x20u && ch <= 0x7Eu) {
            dst[outIdx++] = static_cast<char>(ch);
        } else {
            dst[outIdx++] = ' ';
        }
    }
    while (outIdx > 0 && dst[outIdx - 1] == ' ') {
        --outIdx;
    }
    dst[outIdx] = '\0';
}

static void TryExtractEirName(const u8* eir, int eirLen, char* outName, int outCap, bool& outFound) {
    outFound = false;
    if (!eir || eirLen <= 0 || !outName || outCap <= 1) return;
    int pos = 0;
    while (pos + 2 <= eirLen) {
        u8 fieldLen = eir[pos];
        if (fieldLen == 0) break;
        if (pos + 1 + static_cast<int>(fieldLen) > eirLen) break;
        u8 adType = eir[pos + 1];
        if (adType == 0x09u || (adType == 0x08u && !outFound)) {
            int nameLen = static_cast<int>(fieldLen) - 1;
            if (nameLen > 0) {
                SanitizeAsciiName(&eir[pos + 2], nameLen, outName, outCap);
                if (outName[0] != '\0') {
                    outFound = true;
                    if (adType == 0x09u) return;
                }
            }
        }
        pos += 1 + static_cast<int>(fieldLen);
    }
}

static int FindOrAddDiscovered(BtDiscoveredDevice* list, int& count, int maxCount, const u8 bdAddr[6]) {
    for (int i = 0; i < count; ++i) {
        if (memcmp(list[i].bdAddr, bdAddr, 6) == 0) {
            return i;
        }
    }
    if (count >= maxCount) {
        return -1;
    }
    int idx = count++;
    memset(&list[idx], 0, sizeof(list[idx]));
    memcpy(list[idx].bdAddr, bdAddr, 6);
    FormatBtMac(bdAddr, list[idx].macStr);
    _snprintf(list[idx].name, sizeof(list[idx].name), "%s", list[idx].macStr);
    list[idx].name[sizeof(list[idx].name) - 1] = '\0';
    return idx;
}

// Empuja un evento HCI completo desde DPC al buffer circular SPSC (cero locks ni E/S).
static void PushHciEventFromDpc(const u8* data, u16 len) {
    if (!data || len < 2 || len > kHciEvtMaxBytes) return;
    LONG prod = g_drv.evtProd;
    LONG cons = InterlockedCompareExchange(&g_drv.evtCons, 0, 0);
    __lwsync();
    if ((prod - cons) >= kHciEvtRingCap) {
        InterlockedIncrement(&g_drv.evtDropped);
        return;
    }
    LONG slotIdx = prod & (kHciEvtRingCap - 1);
    memcpy(g_drv.evtRing[slotIdx].data, data, len);
    g_drv.evtRing[slotIdx].len = len;
    __lwsync();
    InterlockedIncrement(&g_drv.evtProd);
}

static bool PopHciEvent(u8* outData, u16& outLen, u16 cap) {
    LONG cons = g_drv.evtCons;
    LONG prod = InterlockedCompareExchange(&g_drv.evtProd, 0, 0);
    __lwsync();
    if (cons == prod) {
        return false;
    }
    LONG slotIdx = cons & (kHciEvtRingCap - 1);
    u16 len = g_drv.evtRing[slotIdx].len;
    if (len > cap) len = cap;
    memcpy(outData, g_drv.evtRing[slotIdx].data, len);
    outLen = len;
    __lwsync();
    InterlockedIncrement(&g_drv.evtCons);
    return true;
}

static void FlushHciEvents() {
    u8 dumpBuf[kHciEvtMaxBytes];
    u16 dumpLen = 0;
    // Acotado: un dongle que no para de emitir eventos no debe atrapar al worker.
    for (int i = 0; i < 256 && PopHciEvent(dumpBuf, dumpLen, sizeof(dumpBuf)); ++i) {
    }
}

static void PushAclFromDpc(const u8* data, u16 len) {
    if (!data || len == 0 || len > kAclMaxBytes) return;
    LONG prod = g_drv.aclProd;
    LONG cons = InterlockedCompareExchange(&g_drv.aclCons, 0, 0);
    __lwsync();
    if ((prod - cons) >= kAclRxRingCap) {
        return;
    }
    LONG slotIdx = prod & (kAclRxRingCap - 1);
    memcpy(g_drv.aclRing[slotIdx].data, data, len);
    g_drv.aclRing[slotIdx].len = len;
    __lwsync();
    InterlockedIncrement(&g_drv.aclProd);
}

static bool PopAclPacket(u8* outData, u16& outLen, u16 cap) {
    LONG cons = g_drv.aclCons;
    LONG prod = InterlockedCompareExchange(&g_drv.aclProd, 0, 0);
    __lwsync();
    if (cons == prod) {
        return false;
    }
    LONG slotIdx = cons & (kAclRxRingCap - 1);
    u16 len = g_drv.aclRing[slotIdx].len;
    if (len > cap) len = cap;
    memcpy(outData, g_drv.aclRing[slotIdx].data, len);
    outLen = len;
    __lwsync();
    InterlockedIncrement(&g_drv.aclCons);
    return true;
}

// Forward declarations de callbacks USBD (ejecutan en contexto DPC)
static LONG OnControlCompleteCb(void* trb, LONG status);
static LONG OnInterruptCompleteCb(void* trb, LONG status);
static LONG OnBulkInCompleteCb(void* trb, LONG status);
static LONG OnBulkOutCompleteCb(void* trb, LONG status);
static LONG OnCloseCompleteCb(void* trb, LONG status);
static void SubmitInterruptInFromDpc();
static void SubmitBulkInFromDpc();

static inline UsbTrb* GetBulkOutTrb(u32 slot) {
    return ((slot & 1u) == 0u) ? &g_drv.bulkOutTrb0 : &g_drv.bulkOutTrb1;
}

// ---------------------------------------------------------------------------
// Serializador de llamadas USBD en el procesador DPC de USBD (kernel 17559).
// USBD no toma locks internos (manipula las listas OHCI/EHCI directamente):
// llamar a QueueAsyncTransfer/CancelAsyncTransfer/Close/Reset desde el hilo
// worker (CPU 5) mientras los callbacks DPC (Bulk IN 250-800 Hz + Intr IN)
// corren en el procesador de USBD corrompia las listas del kernel y congelaba
// la consola al usar audio BT + mando BT simultaneamente.
// ---------------------------------------------------------------------------
struct Kdpc360Local {
    u16 type;
    u8  inserted;
    u8  target_processor;
    void* flink;
    void* blink;
    void (*routine)(void*, void*, void*, void*);
    void* context;
    void* arg1;
    void* arg2;
};

enum BtUsbdCallOp {
    BT_USBD_OP_NONE = 0,
    BT_USBD_OP_QUEUE_BT,
    BT_USBD_OP_QUEUE_RAW,
    BT_USBD_OP_CANCEL_BT,
    BT_USBD_OP_CANCEL_RAW,
    BT_USBD_OP_ARM_INTR,
    BT_USBD_OP_ARM_BULK_IN,
    BT_USBD_OP_CLOSE_BEGIN,
    BT_USBD_OP_CLOSE_EP_RAW,
    BT_USBD_OP_CLOSE_DEFAULT_RAW,
    BT_USBD_OP_REMOVE_COMPLETE_RAW,
    BT_USBD_OP_RESET_DEV
};

enum BtUsbdTag {
    BT_USBD_TAG_NONE = 0,
    BT_USBD_TAG_CTRL = 1,
    BT_USBD_TAG_BULKOUT0 = 2,
    BT_USBD_TAG_BULKOUT1 = 3
};

struct BtUsbdCallEntry {
    volatile LONG  ready;
    u32            op;
    void*          node;
    void*          trb;
    u32            tag;
    volatile LONG* doneFlag;
    volatile LONG* outStatus;
};

static const u32 kBtUsbdCallRingCap = 64u; // potencia de 2
typedef void (*KeInitDpc_fn)(Kdpc360Local*, void (*)(void*, void*, void*, void*), void*);
typedef u32  (*KeInsertDpc_fn)(Kdpc360Local*, void*, void*);

static Kdpc360Local    g_btUsbdDpc;
static KeInitDpc_fn    g_pKeInitDpc = NULL;
static KeInsertDpc_fn  g_pKeInsertDpc = NULL;
static volatile LONG   g_btUsbdDpcReady = 0;
static volatile LONG   g_btUsbdDrainBusy = 0;
static volatile LONG   g_btUsbdCallHead = 0;
static volatile u32    g_btUsbdCallTail = 0;
static BtUsbdCallEntry g_btUsbdCalls[kBtUsbdCallRingCap];

static void FailTaggedBtTransferFromDpc(u32 tag, LONG status) {
    if (tag == BT_USBD_TAG_CTRL) {
        InterlockedExchange(&g_drv.ctrlStatus, status);
        InterlockedExchange(&g_drv.ctrlPending, 0);
    } else if (tag == BT_USBD_TAG_BULKOUT0) {
        InterlockedExchange(&g_drv.bulkOutSlotBusy[0], 0);
        InterlockedExchange(&g_drv.bulkOutStatus, status);
        if (InterlockedCompareExchange(&g_drv.bulkOutSlotBusy[1], 0, 0) == 0) {
            InterlockedExchange(&g_drv.bulkOutPending, 0);
        }
    } else if (tag == BT_USBD_TAG_BULKOUT1) {
        InterlockedExchange(&g_drv.bulkOutSlotBusy[1], 0);
        InterlockedExchange(&g_drv.bulkOutStatus, status);
        if (InterlockedCompareExchange(&g_drv.bulkOutSlotBusy[0], 0, 0) == 0) {
            InterlockedExchange(&g_drv.bulkOutPending, 0);
        }
    }
}

static void ExecuteBtUsbdEntryOnDpc(const BtUsbdCallEntry& c) {
    __try {
        switch (c.op) {
            case BT_USBD_OP_QUEUE_BT: {
                const bool stale = (!c.node || !c.trb || c.node != g_drv.device ||
                                    !g_drv.p_QueueAsyncTransfer ||
                                    InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
                                    InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0);
                if (stale) {
                    FailTaggedBtTransferFromDpc(c.tag, STATUS_UNSUCCESSFUL);
                } else {
                    g_drv.p_QueueAsyncTransfer(c.node, c.trb);
                }
                break;
            }
            case BT_USBD_OP_QUEUE_RAW: {
                if (c.node && c.trb && g_drv.p_QueueAsyncTransfer &&
                    IsMemoryAddressValid(c.node) && IsMemoryAddressValid(c.trb)) {
                    g_drv.p_QueueAsyncTransfer(c.node, c.trb);
                }
                break;
            }
            case BT_USBD_OP_CANCEL_BT: {
                if (c.trb && g_drv.p_CancelAsyncTransfer && g_drv.device != NULL) {
                    g_drv.p_CancelAsyncTransfer(c.trb);
                }
                break;
            }
            case BT_USBD_OP_CANCEL_RAW: {
                if (c.trb && g_drv.p_CancelAsyncTransfer && IsMemoryAddressValid(c.trb)) {
                    g_drv.p_CancelAsyncTransfer(c.trb);
                }
                break;
            }
            case BT_USBD_OP_ARM_INTR: {
                InterlockedExchange(&g_drv.intrArmPosted, 0);
                if (InterlockedCompareExchange(&g_drv.intrArmed, 0, 0) == 0 &&
                    InterlockedCompareExchange(&g_drv.removing, 0, 0) == 0 &&
                    InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) == 0 &&
                    g_drv.device != NULL && g_drv.intrTrb.endpoint != 0) {
                    SubmitInterruptInFromDpc();
                }
                break;
            }
            case BT_USBD_OP_ARM_BULK_IN: {
                InterlockedExchange(&g_drv.bulkInArmPosted, 0);
                if (InterlockedCompareExchange(&g_drv.bulkInArmed, 0, 0) == 0 &&
                    InterlockedCompareExchange(&g_drv.removing, 0, 0) == 0 &&
                    InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) == 0 &&
                    g_drv.device != NULL && g_drv.bulkInHandle != 0) {
                    SubmitBulkInFromDpc();
                }
                break;
            }
            case BT_USBD_OP_CLOSE_BEGIN: {
                if (g_drv.device != NULL) {
                    g_drv.closeTrb.callback = reinterpret_cast<u32>(OnCloseCompleteCb);
                    OnCloseCompleteCb(NULL, 0);
                }
                break;
            }
            case BT_USBD_OP_CLOSE_EP_RAW: {
                if (c.node && c.trb && g_drv.p_CloseEndpoint &&
                    IsMemoryAddressValid(c.node) && IsMemoryAddressValid(c.trb)) {
                    g_drv.p_CloseEndpoint(c.node, c.trb);
                }
                break;
            }
            case BT_USBD_OP_CLOSE_DEFAULT_RAW: {
                if (c.node && c.trb && g_drv.p_CloseDefaultEndpoint &&
                    IsMemoryAddressValid(c.node) && IsMemoryAddressValid(c.trb)) {
                    g_drv.p_CloseDefaultEndpoint(c.node, c.trb);
                }
                break;
            }
            case BT_USBD_OP_REMOVE_COMPLETE_RAW: {
                if (c.node && g_drv.p_RemoveDeviceComplete && IsMemoryAddressValid(c.node)) {
                    g_drv.p_RemoveDeviceComplete(c.node);
                }
                break;
            }
            case BT_USBD_OP_RESET_DEV: {
                NTSTATUS st = STATUS_UNSUCCESSFUL;
                if (c.node && g_drv.p_ResetDevice && IsMemoryAddressValid(c.node)) {
                    st = g_drv.p_ResetDevice(c.node);
                }
                if (c.outStatus) {
                    InterlockedExchange(c.outStatus, static_cast<LONG>(st));
                }
                if (c.doneFlag) {
                    InterlockedExchange(c.doneFlag, 1);
                }
                break;
            }
            default:
                break;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (c.op == BT_USBD_OP_QUEUE_BT) {
            FailTaggedBtTransferFromDpc(c.tag, static_cast<LONG>(GetExceptionCode()));
        } else if (c.op == BT_USBD_OP_ARM_INTR) {
            InterlockedExchange(&g_drv.intrArmPosted, 0);
        } else if (c.op == BT_USBD_OP_ARM_BULK_IN) {
            InterlockedExchange(&g_drv.bulkInArmPosted, 0);
        } else if (c.op == BT_USBD_OP_RESET_DEV) {
            if (c.outStatus) InterlockedExchange(c.outStatus, STATUS_UNSUCCESSFUL);
            if (c.doneFlag) InterlockedExchange(c.doneFlag, 1);
        }
    }
}

static void DrainBtUsbdCallsFromDpc() {
    if (InterlockedCompareExchange(&g_btUsbdDpcReady, 0, 0) == 0) return;
    if (InterlockedCompareExchange(&g_btUsbdDrainBusy, 1, 0) != 0) return;
    __try {
        for (;;) {
            const u32 head = static_cast<u32>(InterlockedCompareExchange(&g_btUsbdCallHead, 0, 0));
            if (g_btUsbdCallTail == head) break;
            BtUsbdCallEntry& c = g_btUsbdCalls[g_btUsbdCallTail & (kBtUsbdCallRingCap - 1u)];
            if (InterlockedCompareExchange(&c.ready, 0, 0) == 0) break;
            __lwsync();
            BtUsbdCallEntry copy = c;
            __lwsync();
            InterlockedExchange(&c.ready, 0);
            g_btUsbdCallTail = g_btUsbdCallTail + 1u;
            ExecuteBtUsbdEntryOnDpc(copy);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    __lwsync();
    InterlockedExchange(&g_btUsbdDrainBusy, 0);
}

static void BtUsbdCallDpcRoutine(void* /*dpc*/, void* /*ctx*/, void* /*arg1*/, void* /*arg2*/) {
    DrainBtUsbdCallsFromDpc();
}

static void InitBtUsbdDpcSerializer() {
    InterlockedExchange(&g_btUsbdDpcReady, 0);
    InterlockedExchange(&g_btUsbdDrainBusy, 0);
    InterlockedExchange(&g_btUsbdCallHead, 0);
    g_btUsbdCallTail = 0;
    memset(g_btUsbdCalls, 0, sizeof(g_btUsbdCalls));
    memset(&g_btUsbdDpc, 0, sizeof(g_btUsbdDpc));

    __try {
        if (*(volatile u32*)0x800D6184u != 0x3D60801Bu ||
            *(volatile u32*)0x800D618Cu != 0x3BCB8048u ||
            *(volatile u16*)0x801721D0u != 0x0013u) {
            LogInfo("[BT] USBD DPC serializer: firma 17559 ausente; usando modo directo compatible.");
            return;
        }
        g_pKeInitDpc   = reinterpret_cast<KeInitDpc_fn>(ResolveModuleExport("xboxkrnl.exe", ORD_KE_INIT_DPC));
        g_pKeInsertDpc = reinterpret_cast<KeInsertDpc_fn>(ResolveModuleExport("xboxkrnl.exe", ORD_KE_INSERT_DPC));
        if (!g_pKeInitDpc || !g_pKeInsertDpc) {
            return;
        }
        const u8 usbdProc = *(volatile u8*)(0x801721D0u + 3u);
        g_pKeInitDpc(&g_btUsbdDpc, BtUsbdCallDpcRoutine, NULL);
        g_btUsbdDpc.target_processor = usbdProc;
        __lwsync();
        InterlockedExchange(&g_btUsbdDpcReady, 1);
        LogInfo("[BT] Serializador DPC USBD activo (proc=%u); todas las llamadas USBD serializadas.",
                static_cast<unsigned>(usbdProc));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        InterlockedExchange(&g_btUsbdDpcReady, 0);
    }
}

static bool PostBtUsbdCall(u32 op, void* node, void* trb, u32 tag,
                           volatile LONG* doneFlag = NULL,
                           volatile LONG* outStatus = NULL) {
    if (InterlockedCompareExchange(&g_btUsbdDpcReady, 0, 0) == 0 || !g_pKeInsertDpc) {
        BtUsbdCallEntry direct;
        direct.ready = 1;
        direct.op = op;
        direct.node = node;
        direct.trb = trb;
        direct.tag = tag;
        direct.doneFlag = doneFlag;
        direct.outStatus = outStatus;
        ExecuteBtUsbdEntryOnDpc(direct);
        return true;
    }

    for (int wait = 0; wait < 200; ++wait) {
        const LONG h = InterlockedCompareExchange(&g_btUsbdCallHead, 0, 0);
        const u32 t = g_btUsbdCallTail;
        if (static_cast<u32>(h) - t >= kBtUsbdCallRingCap) {
            g_pKeInsertDpc(&g_btUsbdDpc, NULL, NULL);
            Sleep(1);
            continue;
        }
        if (InterlockedCompareExchange(&g_btUsbdCallHead, h + 1, h) == h) {
            BtUsbdCallEntry& c = g_btUsbdCalls[static_cast<u32>(h) & (kBtUsbdCallRingCap - 1u)];
            for (int sw = 0; sw < 100 && InterlockedCompareExchange(&c.ready, 0, 0) != 0; ++sw) {
                g_pKeInsertDpc(&g_btUsbdDpc, NULL, NULL);
                Sleep(1);
            }
            c.op = op;
            c.node = node;
            c.trb = trb;
            c.tag = tag;
            c.doneFlag = doneFlag;
            c.outStatus = outStatus;
            __lwsync();
            InterlockedExchange(&c.ready, 1);
            __lwsync();
            g_pKeInsertDpc(&g_btUsbdDpc, NULL, NULL);
            return true;
        }
    }
    return false;
}

static void RequestArmInterruptInFromWorker() {
    if (InterlockedCompareExchange(&g_drv.intrArmed, 0, 0) != 0) return;
    if (InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
        InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0 ||
        g_drv.device == NULL || g_drv.intrTrb.endpoint == 0) {
        return;
    }
    if (InterlockedCompareExchange(&g_drv.intrArmPosted, 1, 0) == 0) {
        if (!PostBtUsbdCall(BT_USBD_OP_ARM_INTR, g_drv.device, NULL, BT_USBD_TAG_NONE)) {
            InterlockedExchange(&g_drv.intrArmPosted, 0);
        }
    }
}

static void RequestArmBulkInFromWorker() {
    if (InterlockedCompareExchange(&g_drv.bulkInArmed, 0, 0) != 0) return;
    if (InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
        InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0 ||
        g_drv.device == NULL || g_drv.bulkInHandle == 0) {
        return;
    }
    if (InterlockedCompareExchange(&g_drv.bulkInArmPosted, 1, 0) == 0) {
        if (!PostBtUsbdCall(BT_USBD_OP_ARM_BULK_IN, g_drv.device, NULL, BT_USBD_TAG_NONE)) {
            InterlockedExchange(&g_drv.bulkInArmPosted, 0);
        }
    }
}

static NTSTATUS ResetDeviceSerialized(void* devNode) {
    if (!devNode || !g_drv.p_ResetDevice) return STATUS_UNSUCCESSFUL;
    volatile LONG done = 0;
    volatile LONG status = STATUS_UNSUCCESSFUL;
    if (!PostBtUsbdCall(BT_USBD_OP_RESET_DEV, devNode, NULL, BT_USBD_TAG_NONE, &done, &status)) {
        return STATUS_UNSUCCESSFUL;
    }
    for (int w = 0; w < 200 && InterlockedCompareExchange(&done, 0, 0) == 0; ++w) {
        Sleep(5);
    }
    return static_cast<NTSTATUS>(InterlockedCompareExchange(&status, 0, 0));
}

static void SubmitInterruptInFromDpc() {
    __try {
        if (!g_drv.device || g_drv.intrTrb.endpoint == 0 ||
            !g_drv.p_QueueAsyncTransfer ||
            InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
            InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0) {
            return;
        }
        if (InterlockedCompareExchange(&g_drv.intrArmed, 1, 0) != 0) {
            return; // Ya hay un URB Interrupt IN activo
        }
        u16 maxPkt = g_drv.adapterInfo.intrInMaxPkt;
        if (maxPkt == 0 || maxPkt > 64u) {
            maxPkt = 16u;
        }
        memset(g_drv.intrRxChunk, 0, maxPkt);
        g_drv.intrTrb.buffer        = g_drv.intrRxChunk;
        g_drv.intrTrb.length        = maxPkt;
        g_drv.intrTrb.flags         = 1;
        g_drv.intrTrb.callback      = reinterpret_cast<u32>(OnInterruptCompleteCb);
        g_drv.intrTrb.savedEndpoint = g_drv.intrTrb.endpoint;
        g_drv.p_QueueAsyncTransfer(g_drv.device, &g_drv.intrTrb);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        InterlockedExchange(&g_drv.intrArmed, 0);
    }
}

static void SubmitBulkInFromDpc() {
    __try {
        if (!g_drv.device || g_drv.bulkInHandle == 0 ||
            !g_drv.p_QueueAsyncTransfer ||
            InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
            InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0) {
            return;
        }
        if (InterlockedCompareExchange(&g_drv.bulkInArmed, 1, 0) != 0) {
            return;
        }
        memset(g_drv.bulkRxBuf, 0, sizeof(g_drv.bulkRxBuf));
        g_drv.bulkInTrb.endpoint      = g_drv.bulkInHandle;
        g_drv.bulkInTrb.buffer        = g_drv.bulkRxBuf;
        g_drv.bulkInTrb.length        = static_cast<u32>(sizeof(g_drv.bulkRxBuf));
        g_drv.bulkInTrb.flags         = 1;
        g_drv.bulkInTrb.callback      = reinterpret_cast<u32>(OnBulkInCompleteCb);
        g_drv.bulkInTrb.savedEndpoint = g_drv.bulkInHandle;
        g_drv.p_QueueAsyncTransfer(g_drv.device, &g_drv.bulkInTrb);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        InterlockedExchange(&g_drv.bulkInArmed, 0);
    }
}

static LONG OnBulkInCompleteCb(void* /*trb*/, LONG status) {
    InterlockedExchange(&g_drv.bulkInArmed, 0);
    __try {
        if (InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
            InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0 ||
            g_drv.device == NULL) {
            return 0;
        }
        bool shouldRearm = false;
        if (status == 0) {
            InterlockedExchange(&g_drv.consecutiveBulkInErrors, 0);
            u32 n = g_drv.bulkInTrb.length;
            if (n == 0 || n > static_cast<u32>(sizeof(g_drv.bulkRxBuf))) {
                u16 aclLen = BT_READ_LE16(&g_drv.bulkRxBuf[2]);
                if (aclLen > 0u && (4u + aclLen) <= static_cast<u32>(sizeof(g_drv.bulkRxBuf))) {
                    n = static_cast<u32>(4u + aclLen);
                } else if (n > static_cast<u32>(sizeof(g_drv.bulkRxBuf))) {
                    n = static_cast<u32>(sizeof(g_drv.bulkRxBuf));
                }
            }
            if (n > 0) {
                // FIX-1 (crash con 2 dispositivos): la transferencia Bulk IN puede
                // traer VARIOS paquetes ACL concatenados (el RTL8761BU empaqueta;
                // con mando+audio es la norma). Antes TODO el bloque se empujaba
                // como UN solo paquete y se perdian los demas. Recorrer el buffer
                // y empujar un paquete por cada header ACL.
                u32 off = 0u;
                while (off + 4u <= n) {
                    u16 aclLen = BT_READ_LE16(&g_drv.bulkRxBuf[off + 2u]);
                    if (aclLen == 0u || off + 4u + aclLen > n) {
                        if (off == 0u) {
                            PushAclFromDpc(g_drv.bulkRxBuf, static_cast<u16>(n));
                        }
                        break;
                    }
                    PushAclFromDpc(g_drv.bulkRxBuf + off, static_cast<u16>(4u + aclLen));
                    off += 4u + aclLen;
                }
            }
            shouldRearm = true;
        } else if (status != static_cast<LONG>(0xC0000120L)) {
            InterlockedExchange(&g_drv.lastBulkError, status);
            InterlockedExchange(&g_drv.bulkErrorPending, 1);
            if (InterlockedIncrement(&g_drv.consecutiveBulkInErrors) < 16) {
                shouldRearm = true;
            }
        }

        if (shouldRearm) {
            if (InterlockedCompareExchange(&g_drv.bulkInDepth, 1, 0) != 0) {
                InterlockedExchange(&g_drv.bulkInAgain, 1);
                return 0;
            }
            // Rearme ACOTADO: este callback corre en contexto DPC. Si el dongle
            // siempre tiene datos listos (AVRCP del GM-12 reintentando, rafaga
            // ACL), un do-while sin limite giraba en DISPATCH_LEVEL y congelaba
            // la consola. Maximo 3 rearme aqui; el hilo worker rearma el resto.
            for (int rearm = 0; rearm < 3; ++rearm) {
                InterlockedExchange(&g_drv.bulkInAgain, 0);
                SubmitBulkInFromDpc();
                if (InterlockedExchange(&g_drv.bulkInAgain, 0) == 0) break;
                if (InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
                    InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0) {
                    break;
                }
            }
            InterlockedExchange(&g_drv.bulkInAgain, 0);
            InterlockedExchange(&g_drv.bulkInDepth, 0);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        InterlockedExchange(&g_drv.bulkInDepth, 0);
    }
    DrainBtUsbdCallsFromDpc();
    return 0;
}

static LONG OnBulkOutCompleteCb(void* trb, LONG status) {
    if (trb == GetBulkOutTrb(0)) {
        InterlockedExchange(&g_drv.bulkOutSlotBusy[0], 0);
    } else if (trb == GetBulkOutTrb(1)) {
        InterlockedExchange(&g_drv.bulkOutSlotBusy[1], 0);
    } else {
        InterlockedExchange(&g_drv.bulkOutSlotBusy[0], 0);
        InterlockedExchange(&g_drv.bulkOutSlotBusy[1], 0);
        InterlockedExchange(&g_drv.hciInitRetries, 0);
    }
    InterlockedExchange(&g_drv.bulkOutStatus, status);
    if (InterlockedCompareExchange(&g_drv.bulkOutSlotBusy[0], 0, 0) == 0 &&
        InterlockedCompareExchange(&g_drv.bulkOutSlotBusy[1], 0, 0) == 0) {
        InterlockedExchange(&g_drv.bulkOutPending, 0);
    }
    if (status != 0) {
        if (InterlockedIncrement(&g_drv.bulkOutFailStreak) >= 3) {
            InterlockedExchange(&g_drv.bulkOutFailStreak, 0);
            InterlockedExchange(&g_drv.recoverRequested, 1);
        }
    } else {
        InterlockedExchange(&g_drv.bulkOutFailStreak, 0);
    }
    DrainBtUsbdCallsFromDpc();
    return 0;
}

static LONG OnControlCompleteCb(void* /*trb*/, LONG status) {
    InterlockedExchange(&g_drv.ctrlStatus, status);
    InterlockedExchange(&g_drv.ctrlPending, 0);

    __try {
        if (InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
            InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0 ||
            g_drv.device == NULL) {
            return 0;
        }

        if (status != 0) {
            if (InterlockedCompareExchange(&g_drv.stage, 0, 0) == USB_STAGE_SET_CONFIG) {
                InterlockedExchange(&g_drv.lastUsbError, status);
                InterlockedExchange(&g_drv.stage, USB_STAGE_ERROR);
                InterlockedExchange(&g_drv.errorLogPending, 1);
            }
            return 0;
        }

        if (InterlockedCompareExchange(&g_drv.stage, 0, 0) == USB_STAGE_SET_CONFIG) {
            // Abrir Endpoint Interrupt IN (eventos HCI)
            NTSTATUS st = g_drv.p_OpenEndpoint(
                g_drv.device,
                USB_EP_TYPE_INTERRUPT,
                g_drv.adapterInfo.intrInAddr,
                g_drv.adapterInfo.intrInMaxPkt,
                g_drv.adapterInfo.intrInInterval,
                &g_drv.intrTrb.endpoint
            );
            if (!NT_SUCCESS(st) || g_drv.intrTrb.endpoint == 0) {
                InterlockedExchange(&g_drv.lastUsbError, st);
                InterlockedExchange(&g_drv.stage, USB_STAGE_ERROR);
                InterlockedExchange(&g_drv.errorLogPending, 1);
                return 0;
            }

            // Abrir Endpoints Bulk IN/OUT si están disponibles (listos para ACL Fase 2.3)
            if (g_drv.adapterInfo.hasBulkIn) {
                NTSTATUS stIn = g_drv.p_OpenEndpoint(
                    g_drv.device,
                    USB_EP_TYPE_BULK,
                    g_drv.adapterInfo.bulkInAddr,
                    g_drv.adapterInfo.bulkInMaxPkt,
                    0,
                    &g_drv.bulkInTrb.endpoint
                );
                g_drv.bulkInHandle = NT_SUCCESS(stIn) ? g_drv.bulkInTrb.endpoint : 0;
            }
            if (g_drv.adapterInfo.hasBulkOut) {
                u32 outEp = 0;
                NTSTATUS stOut = g_drv.p_OpenEndpoint(
                    g_drv.device,
                    USB_EP_TYPE_BULK,
                    g_drv.adapterInfo.bulkOutAddr,
                    g_drv.adapterInfo.bulkOutMaxPkt,
                    0,
                    &outEp
                );
                g_drv.bulkOutHandle = NT_SUCCESS(stOut) ? outEp : 0;
                GetBulkOutTrb(0)->endpoint = g_drv.bulkOutHandle;
                GetBulkOutTrb(1)->endpoint = g_drv.bulkOutHandle;
            }

            g_drv.evtAccumLen = 0;
            SubmitInterruptInFromDpc();

            InterlockedExchange(&g_drv.stage, USB_STAGE_HCI_INIT);
            InterlockedExchange(&g_drv.attachLogPending, 1);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        InterlockedExchange(&g_drv.lastUsbError, static_cast<LONG>(0xE0010099L));
        InterlockedExchange(&g_drv.stage, USB_STAGE_ERROR);
        InterlockedExchange(&g_drv.errorLogPending, 1);
    }
    DrainBtUsbdCallsFromDpc();
    return 0;
}

static LONG OnInterruptCompleteCb(void* /*trb*/, LONG status) {
    InterlockedExchange(&g_drv.intrArmed, 0);

    __try {
        if (InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
            InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0 ||
            g_drv.device == NULL) {
            DrainBtUsbdCallsFromDpc();
            return 0;
        }

        bool shouldRearm = false;
        if (status == 0) {
            InterlockedExchange(&g_drv.consecutiveIntrErrors, 0);
            size_t rxLen = static_cast<size_t>(g_drv.intrTrb.length);
            if (rxLen > 64u) {
                rxLen = 64u;
            }

            if (rxLen > 0) {
                // Descartar relleno de ceros cuando no hay paquete HCI en ensamblado
                if (g_drv.evtAccumLen == 0u && g_drv.intrRxChunk[0] == 0x00u) {
                    shouldRearm = true;
                } else if (g_drv.evtAccumLen + rxLen > kHciEvtAccumCap) {
                    g_drv.evtAccumLen = 0u;
                    shouldRearm = true;
                } else {
                    memcpy(g_drv.evtAccum + g_drv.evtAccumLen, g_drv.intrRxChunk, rxLen);
                    g_drv.evtAccumLen += rxLen;

                    // FIX-2 (crash con 2 dispositivos): el chunk Interrupt IN puede
                    // traer DOS eventos HCI coalescidos (p. ej. Number of Completed
                    // Packets de DOS handles). Procesar TODOS los eventos del buffer.
                    while (g_drv.evtAccumLen >= 2u) {
                        // El resto es relleno de ceros del bloque de 16 bytes: terminar
                        if (g_drv.evtAccum[0] == 0x00u && g_drv.evtAccum[1] == 0x00u) {
                            g_drv.evtAccumLen = 0u;
                            break;
                        }
                        size_t expectedLen = 2u + static_cast<size_t>(g_drv.evtAccum[1]);
                        if (expectedLen > kHciEvtMaxBytes || expectedLen < 2u) {
                            g_drv.evtAccumLen = 0u;
                            break;
                        }
                        if (g_drv.evtAccumLen < expectedLen) {
                            break; // evento incompleto: esperar el proximo chunk
                        }
                        PushHciEventFromDpc(g_drv.evtAccum, static_cast<u16>(expectedLen));
                        g_drv.evtAccumLen -= expectedLen;
                        if (g_drv.evtAccumLen > 0u) {
                            memmove(g_drv.evtAccum, g_drv.evtAccum + expectedLen, g_drv.evtAccumLen);
                        }
                    }
                    shouldRearm = true;
                }
            } else {
                shouldRearm = true;
            }
        } else {
            // Descartar fragmento incompleto si hubo error transitorio y rearmar EP 0x83
            g_drv.evtAccumLen = 0u;
            if (status != static_cast<LONG>(0xC0000120L)) {
                InterlockedExchange(&g_drv.lastUsbError, status);
                InterlockedExchange(&g_drv.errorLogPending, 1);
                LONG errs = InterlockedIncrement(&g_drv.consecutiveIntrErrors);
                if (errs < 16) {
                    shouldRearm = true;
                }
            }
        }

        if (shouldRearm) {
            if (InterlockedCompareExchange(&g_drv.intrDepth, 1, 0) != 0) {
                InterlockedExchange(&g_drv.intrAgain, 1);
                return 0;
            }
            // Rearme acotado en DPC (max 3 intentos); el resto lo rearma el
            // hilo worker via serializador DPC USBD, evitando desbordar la pila.
            for (int rearm = 0; rearm < 3; ++rearm) {
                InterlockedExchange(&g_drv.intrAgain, 0);
                SubmitInterruptInFromDpc();
                if (InterlockedExchange(&g_drv.intrAgain, 0) == 0) break;
                if (InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
                    InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0) {
                    break;
                }
            }
            InterlockedExchange(&g_drv.intrAgain, 0);
            InterlockedExchange(&g_drv.intrDepth, 0);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_drv.evtAccumLen = 0u;
        InterlockedExchange(&g_drv.intrDepth, 0);
    }
    DrainBtUsbdCallsFromDpc();
    return 0;
}

static LONG OnCloseCompleteCb(void* /*trb*/, LONG /*status*/) {
    void* dev = g_drv.device;
    __try {
        if (!dev) return 0;

        u32 ep = g_drv.bulkInHandle;
        if (ep != 0) {
            g_drv.bulkInHandle = 0;
            g_drv.bulkInTrb.endpoint = 0;
            g_drv.closeTrb.endpoint = ep;
            g_drv.closeTrb.savedEndpoint = ep;
            g_drv.closeTrb.flags = 1;
            g_drv.closeTrb.callback = reinterpret_cast<u32>(OnCloseCompleteCb);
            g_drv.p_CloseEndpoint(dev, &g_drv.closeTrb.endpoint);
            return 0;
        }

        ep = g_drv.bulkOutHandle;
        if (ep != 0) {
            g_drv.bulkOutHandle = 0;
            GetBulkOutTrb(0)->endpoint = 0;
            GetBulkOutTrb(1)->endpoint = 0;
            g_drv.closeTrb.endpoint = ep;
            g_drv.closeTrb.savedEndpoint = ep;
            g_drv.closeTrb.flags = 1;
            g_drv.closeTrb.callback = reinterpret_cast<u32>(OnCloseCompleteCb);
            g_drv.p_CloseEndpoint(dev, &g_drv.closeTrb.endpoint);
            return 0;
        }

        ep = g_drv.intrTrb.endpoint;
        if (ep != 0) {
            g_drv.intrTrb.endpoint = 0;
            g_drv.closeTrb.endpoint = ep;
            g_drv.closeTrb.savedEndpoint = ep;
            g_drv.closeTrb.flags = 1;
            g_drv.closeTrb.callback = reinterpret_cast<u32>(OnCloseCompleteCb);
            g_drv.p_CloseEndpoint(dev, &g_drv.closeTrb.endpoint);
            return 0;
        }

        ep = g_drv.ctrlTrb.trb.endpoint;
        if (ep != 0) {
            g_drv.ctrlTrb.trb.endpoint = 0;
            g_drv.closeTrb.endpoint = ep;
            g_drv.closeTrb.savedEndpoint = ep;
            g_drv.closeTrb.flags = 1;
            g_drv.closeTrb.callback = reinterpret_cast<u32>(OnCloseCompleteCb);
            g_drv.p_CloseDefaultEndpoint(dev, &g_drv.closeTrb.endpoint);
            return 0;
        }

        g_drv.device = NULL;
        g_drv.adapterInfo.usbAttached = false;
        g_drv.adapterInfo.hciReady = false;
        InterlockedExchange(&g_drv.intrArmed, 0);
        InterlockedExchange(&g_drv.intrDepth, 0);
        InterlockedExchange(&g_drv.intrAgain, 0);
        InterlockedExchange(&g_drv.intrArmPosted, 0);
        InterlockedExchange(&g_drv.bulkInArmed, 0);
        InterlockedExchange(&g_drv.bulkInArmPosted, 0);
        InterlockedExchange(&g_drv.ctrlPending, 0);
        InterlockedExchange(&g_drv.bulkOutPending, 0);
        InterlockedExchange(&g_drv.bulkOutSlotBusy[0], 0);
        InterlockedExchange(&g_drv.bulkOutSlotBusy[1], 0);
        InterlockedExchange(&g_drv.removing, 0);
        InterlockedExchange(&g_drv.removeCloseStarted, 0);
        InterlockedExchange(&g_drv.deviceAttachLock, 0);
        InterlockedExchange(&g_drv.attachedViaColdBoot, 0);
        InterlockedExchange(&g_drv.lastInquiryTimedOut, 0);
        InterlockedExchange(&g_drv.stage, USB_STAGE_NONE);
        InterlockedExchange(&g_drv.detachLogPending, 1);
        InterlockedExchange(&g_drv.adapterChangedForUi, 1);
        if (g_drv.p_RemoveDeviceComplete) {
            g_drv.p_RemoveDeviceComplete(dev);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_drv.device = NULL;
        InterlockedExchange(&g_drv.removing, 0);
        InterlockedExchange(&g_drv.removeCloseStarted, 0);
        InterlockedExchange(&g_drv.deviceAttachLock, 0);
        InterlockedExchange(&g_drv.stage, USB_STAGE_NONE);
        if (dev && g_drv.p_RemoveDeviceComplete) {
            g_drv.p_RemoveDeviceComplete(dev);
        }
    }
    DrainBtUsbdCallsFromDpc();
    return 0;
}

// Filtro Fail-Safe estricto en DPC (UsbdMatchDevice):
// - Rechaza inmediatamente VID 0x045E (Wi-Fi, Kinect, mandos Microsoft)
static void NoteAudioPendingMatch(u16 vid, u16 pid) {
    const LONG key = static_cast<LONG>((static_cast<u32>(vid) << 16) | static_cast<u32>(pid));
    if (key == 0) return;
    for (int i = 0; i < 4; ++i) {
        if (InterlockedCompareExchange(&g_drv.audioMatchVidPid[i], 0, 0) == key) return;
    }
    for (int i = 0; i < 4; ++i) {
        if (InterlockedCompareExchange(&g_drv.audioMatchVidPid[i], key, 0) == 0) return;
    }
    InterlockedExchange(&g_drv.audioMatchVidPid[0], key);
}

static bool ConsumeAudioPendingMatch(u16 vid, u16 pid) {
    const LONG key = static_cast<LONG>((static_cast<u32>(vid) << 16) | static_cast<u32>(pid));
    if (key == 0) return false;
    for (int i = 0; i < 4; ++i) {
        if (InterlockedCompareExchange(&g_drv.audioMatchVidPid[i], 0, key) == key) {
            return true;
        }
    }
    return false;
}

static void OnPromoteDriverDpc(void* /*dpc*/, void* /*ctx*/, void* arg1, void* arg2) {
    u32* head = reinterpret_cast<u32*>(0x801A8048u);
    u32* node = reinterpret_cast<u32*>(arg1);
    volatile LONG* result = reinterpret_cast<volatile LONG*>(arg2);
    if (!node || !result) return;

    u32 cur = head[0];
    bool found = false;
    for (int i = 0; i < 32 && cur != 0u && cur != 0x801A8048u; ++i) {
        if (cur == reinterpret_cast<u32>(node)) {
            found = true;
            break;
        }
        cur = *reinterpret_cast<u32*>(cur);
    }
    if (!found) {
        InterlockedExchange(result, -1);
        return;
    }
    if (head[0] == reinterpret_cast<u32>(node)) {
        InterlockedExchange(result, 2);
        return;
    }

    u32 next = node[0];
    u32 prev = node[1];
    *reinterpret_cast<u32*>(prev) = next;
    *reinterpret_cast<u32*>(next + 4u) = prev;

    u32 first = head[0];
    node[0] = first;
    node[1] = 0x801A8048u;
    *reinterpret_cast<u32*>(first + 4u) = reinterpret_cast<u32>(node);
    head[0] = reinterpret_cast<u32>(node);
    __lwsync();
    InterlockedExchange(result, 1);
}

static void PromoteDriverToListHead(UsbDriverObject17559* drv) {
    if (!drv) return;
    __try {
        if (*(volatile u32*)0x800D6184u != 0x3D60801Bu ||
            *(volatile u32*)0x800D618Cu != 0x3BCB8048u ||
            *(volatile u16*)0x801721D0u != 0x0013u) {
            return;
        }
        typedef void (*KeInitDpc_fn)(Kdpc360Local*, void (*)(void*, void*, void*, void*), void*);
        typedef u32  (*KeInsertDpc_fn)(Kdpc360Local*, void*, void*);
        KeInitDpc_fn pInitDpc = reinterpret_cast<KeInitDpc_fn>(ResolveModuleExport("xboxkrnl.exe", ORD_KE_INIT_DPC));
        KeInsertDpc_fn pInsertDpc = reinterpret_cast<KeInsertDpc_fn>(ResolveModuleExport("xboxkrnl.exe", ORD_KE_INSERT_DPC));
        if (!pInitDpc || !pInsertDpc) return;

        static Kdpc360Local s_promoteDpc;
        static volatile LONG s_promoteRes = 0;
        memset(&s_promoteDpc, 0, sizeof(s_promoteDpc));
        InterlockedExchange(&s_promoteRes, 0);
        pInitDpc(&s_promoteDpc, OnPromoteDriverDpc, NULL);
        s_promoteDpc.target_processor = *(volatile u8*)(0x801721D0u + 3u);
        pInsertDpc(&s_promoteDpc, drv, const_cast<LONG*>(&s_promoteRes));
        for (int w = 0; w < 100 && InterlockedCompareExchange(&s_promoteRes, 0, 0) == 0; ++w) {
            Sleep(5);
        }
        LogInfo("[BT] Driver USBD promovido al inicio de K_DRIVER_LIST (res=%d).",
                static_cast<int>(InterlockedCompareExchange(&s_promoteRes, 0, 0)));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

// - Rechaza inmediatamente clase 0x08 (Mass Storage: pendrives / juegos / ABadAvatar+XeUnshackle/BadUpdate)
// - Acepta ÚNICAMENTE interfaz Bluetooth HCI estándar 0xE0/0x01/0x01 en interfaz 0
static u32 UsbdMatchDeviceCb(
    const u8* candidateDesc,
    const UsbDeviceDescriptor* devDesc,
    const UsbDriverObject17559* /*driver*/
) {
    __try {
        if (InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0) {
            return 0;
        }
        if (!candidateDesc || !devDesc || !IsMemoryAddressValid(candidateDesc) || !IsMemoryAddressValid(devDesc)) {
            return 0;
        }
        if (devDesc->bLength < sizeof(UsbDeviceDescriptor) || devDesc->bDescriptorType != 1u) {
            return 0;
        }
        if (candidateDesc[0] < sizeof(UsbInterfaceDescriptor) || candidateDesc[1] != 4u) {
            return 0;
        }

        const u16 vid = BT_LE16(devDesc->idVendor);
        const u16 pid = BT_LE16(devDesc->idProduct);

        // GIP (Xbox One / Series X|S por CABLE): VID 0x045E, interfaz
        // vendor FF/47/D0 en ifNumber 0. NO debe caer en el rechazo de
        // Microsoft; se deja pasar al driver HID para reclamarlo y decodificar
        // el report 0x20. El resto de 0x045E (Wi-Fi/Kinect/360) sigue excluido.
        const bool gipIf =
            (candidateDesc[5] == 0xFFu && candidateDesc[6] == 0x47u &&
             candidateDesc[7] == 0xD0u && candidateDesc[2] == 0u &&
             Hid_IsKnownGipController(vid, pid));
        const bool ajGipIf =
            (candidateDesc[5] == 0xFFu && candidateDesc[6] == 0x47u &&
             candidateDesc[7] == 0xD0u && candidateDesc[2] == 0u);
        const bool ajMt76 =
            (vid == 0x045Eu && (pid == 0x02FEu || pid == 0x02E6u));
        // Adaptadores Xbox Classic -> USB que enumeran como HID estandar
        // (no son XID nativo). Se dejan pasar al driver HID.
        const bool hidIf = (candidateDesc[5] == 0x03u);
        // Xbox Classic nativo (XID): interfaz vendor 0x58/0x42, sin HID.
        const bool xidIf = (candidateDesc[5] == 0x58u && candidateDesc[6] == 0x42u);

        // 1. RECHAZO: Microsoft 0x045E (Wi-Fi, Kinect, mandos 360, XID)
        // SALVO GIP (cable/adaptador MT76), adaptadores HID o XID soportado.
        if (vid == 0x045Eu && !gipIf && !ajGipIf && !ajMt76 && !hidIf && !xidIf) {
            // Anti-spam: MatchDevice se llama por interfaz; solo se anota cuando
            // cambia la firma VID/PID (asi el Wi-Fi no llena el log cada arranque).
            const u32 sig = (static_cast<u32>(vid) << 16) | pid;
            if (static_cast<u32>(g_drv.xinObsSig) != sig) {
                g_drv.xinObsSig      = static_cast<LONG>(sig);
                g_drv.xinObsVid      = vid;
                g_drv.xinObsPid      = pid;
                g_drv.xinObsDevClass = devDesc->bDeviceClass;
                g_drv.xinObsDevSub   = devDesc->bDeviceSubClass;
                g_drv.xinObsDevProto = devDesc->bDeviceProtocol;
                InterlockedExchange(&g_drv.xinObsPending, 1);
            }
            InterlockedIncrement(&g_drv.rejectedMsOrStorageCount);
            return 0;
        }

        // 2. RECHAZO ABSOLUTO: Mass Storage 0x08 (a nivel dispositivo o interfaz)
        if (devDesc->bDeviceClass == USB_CLASS_MASS_STORAGE || candidateDesc[5] == USB_CLASS_MASS_STORAGE) {
            InterlockedIncrement(&g_drv.rejectedMsOrStorageCount);
            return 0;
        }

        // 2a. AmpJack: mandos GIP FF/47/D0 (por cable + jack de auriculares) y adaptador inalambrico MT76
        if (candidateDesc[5] != 0x09u &&
            AmpJack_MatchDevice(candidateDesc, reinterpret_cast<const unsigned char*>(devDesc))) {
            return 1;
        }

        // (Diagnostico de audio eliminado: NO se puede hacer I/O/CRT en MatchDevice,
        // que corre a DISPATCH_LEVEL; eso congelaba la consola.)

        // 2b. HID USB (mandos/teclado/raton) integrado en el MISMO driver USBD.
        // Registrar VID/PID de audio USB para excluir cascos/DACs compuestos
        // (Sony DS4/DualSense se permiten en HidUsb_MatchInterface).
        if (candidateDesc[5] == 0x01u) {
            HidUsb_NoteAudioDevice(vid, pid);
        }
        if (HidUsb_MatchInterface(candidateDesc, devDesc)) {
            return 1;
        }

        // 2c. Audio USB (UAC1) integrado en el MISMO driver USBD (sin segundo registro).
        if (UsbAudio_MatchInterface(candidateDesc, devDesc)) {
            NoteAudioPendingMatch(vid, pid);
            return 1;
        }

        // 2d. Observacion PASIVA de HID (clase 0x03): NO se reclama el dispositivo;
        // el driver nativo sigue atendiendo teclado/raton/mando. Solo se registra
        // VID/PID/subclase/protocolo para diagnostico y para la futura inyeccion.
        if (candidateDesc[5] == 0x03u) {
            g_drv.hidObsVid   = vid;
            g_drv.hidObsPid   = pid;
            g_drv.hidObsSub   = candidateDesc[6];
            g_drv.hidObsProto = candidateDesc[7];
            InterlockedExchange(&g_drv.hidObsPending, 1);
            return 0;
        }

        // 3. Alternate Setting 0. Adaptadores USB compuestos (Bluetooth +
        // Wi-Fi, p. ej. AIC8800D80 368B:8D81) pueden exponer la interfaz HCI
        // 0xE0/01/01 en if=1/2 en vez de if=0. Se acepta cualquier interfaz.
        if (candidateDesc[3] != 0u) {
            return 0;
        }

        // 4. Solo Bluetooth HCI estándar: 0xE0 / 0x01 / 0x01
        const bool ifIsHci =
            (candidateDesc[5] == 0xE0u && candidateDesc[6] == 0x01u && candidateDesc[7] == 0x01u);
        const bool devIsHci =
            (devDesc->bDeviceClass == 0xE0u && devDesc->bDeviceSubClass == 0x01u &&
             devDesc->bDeviceProtocol == 0x01u && candidateDesc[5] == 0xE0u);

        if (!ifIsHci && !devIsHci) {
            return 0;
        }

        // Evitar reclamar un segundo dongle si ya hay uno activo o removiéndose
        if (g_drv.device != NULL || InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0) {
            return 0;
        }

        InterlockedExchange(&g_drv.matchedVidPid, (static_cast<u32>(vid) << 16) | pid);
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

static bool AttachUsbDeviceInternal(void* device, bool fromUsbdAddDevice) {
    if (InterlockedCompareExchange(&g_drv.deviceAttachLock, 1, 0) != 0) {
        return false;
    }

    __try {
        if (!device || g_drv.device != NULL ||
            InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
            InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0) {
            InterlockedExchange(&g_drv.deviceAttachLock, 0);
            return false;
        }

        // Re-verificación Fail-Safe
        const UsbDeviceDescriptor* dd = g_drv.p_GetDeviceDescriptor(device);
        if (!dd || !IsMemoryAddressValid(dd) ||
            dd->bLength < sizeof(UsbDeviceDescriptor) || dd->bDescriptorType != 1u) {
            InterlockedExchange(&g_drv.deviceAttachLock, 0);
            return false;
        }
        const u16 vid = BT_LE16(dd->idVendor);
        const u16 pid = BT_LE16(dd->idProduct);
        const u8 devClass = dd->bDeviceClass;
        if (vid == 0x045Eu ||
            devClass == USB_CLASS_MASS_STORAGE ||
            devClass == 0x09u || // hub
            devClass == 0x01u) { // audio
            // 0xEF composite se permite en la ruta HCI (dongles BT compuestos);
            // la interfaz HCI 0xE0/0x01/0x01 ya se valido en MatchDevice.
            InterlockedIncrement(&g_drv.rejectedMsOrStorageCount);
            InterlockedExchange(&g_drv.deviceAttachLock, 0);
            return false;
        }

        // Endpoint obligatorio: Interrupt IN (eventos HCI)
        const UsbEndpointDescriptor* intrEp = g_drv.p_GetEndpointDescriptor(
            device, 0, USB_EP_TYPE_INTERRUPT, USB_DIR_IN
        );
        if (!intrEp || !IsMemoryAddressValid(intrEp) ||
            intrEp->bLength < sizeof(UsbEndpointDescriptor) ||
            intrEp->bDescriptorType != 5u || (intrEp->bEndpointAddress & 0x80u) == 0) {
            InterlockedExchange(&g_drv.lastUsbError, static_cast<LONG>(0xE0010002L));
            InterlockedExchange(&g_drv.errorLogPending, 1);
            InterlockedExchange(&g_drv.deviceAttachLock, 0);
            return false;
        }

        u16 intrMaxPkt = BT_LE16(intrEp->wMaxPacketSize) & 0x7FFu;
        if (intrMaxPkt == 0 || intrMaxPkt > 64u) {
            intrMaxPkt = 16u;
        }
        u8 intrInterval = intrEp->bInterval ? intrEp->bInterval : 1u;

        // Endpoints Bulk IN/OUT en Interfaz 0 (ACL Fase 2.3)
        const UsbEndpointDescriptor* bulkInEp = g_drv.p_GetEndpointDescriptor(
            device, 0, USB_EP_TYPE_BULK, USB_DIR_IN
        );
        const UsbEndpointDescriptor* bulkOutEp = g_drv.p_GetEndpointDescriptor(
            device, 0, USB_EP_TYPE_BULK, USB_DIR_OUT
        );

        memset(&g_drv.ctrlTrb, 0, sizeof(g_drv.ctrlTrb));
        memset(&g_drv.intrTrb, 0, sizeof(g_drv.intrTrb));
        memset(&g_drv.bulkInTrb, 0, sizeof(g_drv.bulkInTrb));
        memset(&g_drv.bulkOutTrb0, 0, sizeof(g_drv.bulkOutTrb0));
        memset(&g_drv.bulkOutTrb1, 0, sizeof(g_drv.bulkOutTrb1));
        memset(&g_drv.closeTrb, 0, sizeof(g_drv.closeTrb));
        g_drv.bulkInHandle  = 0;
        g_drv.bulkOutHandle = 0;
        g_drv.evtAccumLen   = 0u;
        g_drv.evtProd       = 0;
        g_drv.evtCons       = 0;
        g_drv.aclProd       = 0;
        g_drv.aclCons       = 0;
        InterlockedExchange(&g_drv.intrArmed, 0);
        InterlockedExchange(&g_drv.intrDepth, 0);
        InterlockedExchange(&g_drv.intrAgain, 0);
        InterlockedExchange(&g_drv.intrArmPosted, 0);
        InterlockedExchange(&g_drv.bulkInArmed, 0);
        InterlockedExchange(&g_drv.bulkInArmPosted, 0);
        InterlockedExchange(&g_drv.bulkOutPending, 0);
        InterlockedExchange(&g_drv.bulkOutSlotBusy[0], 0);
        InterlockedExchange(&g_drv.bulkOutSlotBusy[1], 0);
        InterlockedExchange(&g_drv.hciInitRetries, 0);

        memset(&g_drv.adapterInfo, 0, sizeof(g_drv.adapterInfo));
        g_drv.adapterInfo.driverRegistered = (InterlockedCompareExchange(&g_drv.driverRegistered, 0, 0) != 0);
        g_drv.adapterInfo.usbAttached      = true;
        g_drv.adapterInfo.hciReady         = false;
        g_drv.adapterInfo.vendorId         = vid;
        g_drv.adapterInfo.productId        = pid;
        g_drv.adapterInfo.profile          = ResolveBtAdapterProfile(vid, pid);
        _snprintf(g_drv.adapterInfo.macStr, sizeof(g_drv.adapterInfo.macStr), "00:00:00:00:00:00");
        _snprintf(g_drv.adapterInfo.hciVersionStr, sizeof(g_drv.adapterInfo.hciVersionStr), "Iniciando");

        g_drv.adapterInfo.intrInAddr     = intrEp->bEndpointAddress;
        g_drv.adapterInfo.intrInMaxPkt   = intrMaxPkt;
        g_drv.adapterInfo.intrInInterval = intrInterval;

        if (bulkInEp && IsMemoryAddressValid(bulkInEp) &&
            bulkInEp->bLength >= sizeof(UsbEndpointDescriptor) &&
            (bulkInEp->bEndpointAddress & 0x80u) != 0) {
            u16 mps = BT_LE16(bulkInEp->wMaxPacketSize) & 0x7FFu;
            if (mps > 0) {
                g_drv.adapterInfo.hasBulkIn    = true;
                g_drv.adapterInfo.bulkInAddr   = bulkInEp->bEndpointAddress;
                g_drv.adapterInfo.bulkInMaxPkt = mps;
            }
        }
        if (bulkOutEp && IsMemoryAddressValid(bulkOutEp) &&
            bulkOutEp->bLength >= sizeof(UsbEndpointDescriptor) &&
            (bulkOutEp->bEndpointAddress & 0x80u) == 0) {
            u16 mps = BT_LE16(bulkOutEp->wMaxPacketSize) & 0x7FFu;
            if (mps > 0) {
                g_drv.adapterInfo.hasBulkOut    = true;
                g_drv.adapterInfo.bulkOutAddr   = bulkOutEp->bEndpointAddress;
                g_drv.adapterInfo.bulkOutMaxPkt = mps;
            }
        }

        g_drv.device = device;
        InterlockedExchange(&g_drv.removing, 0);
        InterlockedExchange(&g_drv.removeCloseStarted, 0);
        InterlockedExchange(&g_drv.attachedViaColdBoot, fromUsbdAddDevice ? 0 : 1);
        InterlockedExchange(&g_drv.adapterChangedForUi, 1);

        // Abrir EP0 ANTES de completar AddDevice para evitar doble UsbdAddDeviceComplete si falla.
        NTSTATUS stEp0 = g_drv.p_OpenDefaultEndpoint(device, &g_drv.ctrlTrb.trb.endpoint);
        if (!NT_SUCCESS(stEp0) || g_drv.ctrlTrb.trb.endpoint == 0) {
            InterlockedExchange(&g_drv.lastUsbError, stEp0);
            InterlockedExchange(&g_drv.stage, USB_STAGE_ERROR);
            InterlockedExchange(&g_drv.errorLogPending, 1);
            g_drv.device = NULL;
            g_drv.adapterInfo.usbAttached = false;
            InterlockedExchange(&g_drv.deviceAttachLock, 0);
            return false;
        }

        if (fromUsbdAddDevice && g_drv.p_AddDeviceComplete) {
            g_drv.p_AddDeviceComplete(device, STATUS_SUCCESS);
        }

        // Paso USB estándar: SET_CONFIGURATION (1) sobre EP0
        g_drv.ctrlTrb.packet.bmRequestType = 0x00u;
        g_drv.ctrlTrb.packet.bRequest      = 0x09u;
        g_drv.ctrlTrb.packet.wValue        = BT_LE16(1u);
        g_drv.ctrlTrb.packet.wIndex        = BT_LE16(0u);
        g_drv.ctrlTrb.packet.wLength       = BT_LE16(0u);

        g_drv.ctrlTrb.trb.buffer        = NULL;
        g_drv.ctrlTrb.trb.length        = 0;
        g_drv.ctrlTrb.trb.flags         = 1;
        g_drv.ctrlTrb.trb.callback      = reinterpret_cast<u32>(OnControlCompleteCb);
        g_drv.ctrlTrb.trb.savedEndpoint = g_drv.ctrlTrb.trb.endpoint;

        InterlockedExchange(&g_drv.stage, USB_STAGE_SET_CONFIG);
        InterlockedExchange(&g_drv.ctrlPending, 1);
        if (fromUsbdAddDevice) {
            g_drv.p_QueueAsyncTransfer(device, &g_drv.ctrlTrb);
        } else if (!PostBtUsbdCall(BT_USBD_OP_QUEUE_BT, device, &g_drv.ctrlTrb, BT_USBD_TAG_CTRL)) {
            InterlockedExchange(&g_drv.ctrlPending, 0);
            InterlockedExchange(&g_drv.deviceAttachLock, 0);
            // No dejar un g_drv.device a medio adjuntar: el siguiente sondeo
            // debe poder reintentar el reset oficial en vez de creer que ya
            // hay un adaptador operativo.
            g_drv.device = NULL;
            g_drv.adapterInfo.usbAttached = false;
            g_drv.ctrlTrb.trb.endpoint = 0;
            return false;
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (!fromUsbdAddDevice) {
            g_drv.device = NULL;
            g_drv.adapterInfo.usbAttached = false;
        }
        InterlockedExchange(&g_drv.deviceAttachLock, 0);
        return false;
    }
}

// Defensa final antes de reclamar un dispositivo como HID/audio:
// nunca Wi-Fi/Kinect (0x045E), Mass Storage (0x08), hubs (0x09), composite IAD
// (0xEF) ni HCI (0xE0). Para HID tampoco dispositivos de clase audio (0x01).
static bool IsSafeForHidOrAudio(void* device, bool allowAudioClass, bool allowComposite, bool allowMicrosoftHidOrXid) {
    __try {
        if (!device || !g_drv.p_GetDeviceDescriptor) return false;
        const UsbDeviceDescriptor* dd = g_drv.p_GetDeviceDescriptor(device);
        if (!dd || !IsMemoryAddressValid(dd) || dd->bLength < sizeof(UsbDeviceDescriptor)) {
            return false;
        }
        const u16 vid = BT_LE16(dd->idVendor);
        const u16 pid = BT_LE16(dd->idProduct);
        if (vid == 0x045Eu && !Hid_IsKnownGipController(vid, pid) &&
            !Hid_IsXbox360HidPad(vid, pid) && !allowMicrosoftHidOrXid) return false;
        const u8 cls = dd->bDeviceClass;
        if (cls == 0x08u || cls == 0x09u || cls == 0xE0u) return false;
        if (!allowAudioClass && (cls == 0x01u || (cls == 0xEFu && !allowComposite))) return false;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

static void UsbdAddDeviceCb(void* device) {
    u16 vid = 0;
    u16 pid = 0;
    __try {
        if (device && g_drv.p_GetDeviceDescriptor) {
            const UsbDeviceDescriptor* dd = g_drv.p_GetDeviceDescriptor(device);
            if (dd && IsMemoryAddressValid(dd) && dd->bLength >= sizeof(UsbDeviceDescriptor)) {
                vid = BT_LE16(dd->idVendor);
                pid = BT_LE16(dd->idProduct);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        vid = 0;
        pid = 0;
    }

    const int ajKind = AmpJack_ConsumePendingMatch(vid, pid);
    if (ajKind != 0) {
        AmpJack_AddDevice(device, ajKind);
        return;
    }

    bool allowComp = false;
    bool isHidOrXid = false;
    if (HidUsb_HasPendingMatchEx(vid, pid, &allowComp, &isHidOrXid)) {
        if (!IsSafeForHidOrAudio(device, false, allowComp, isHidOrXid)) {
            HidUsb_DiscardPendingMatch(vid, pid);
            InterlockedIncrement(&g_drv.rejectedMsOrStorageCount);
            if (g_drv.p_AddDeviceComplete) {
                g_drv.p_AddDeviceComplete(device, STATUS_UNSUCCESSFUL);
            }
            return;
        }
        HidUsb_AddDevice(device);
        return;
    }
    if (ConsumeAudioPendingMatch(vid, pid)) {
        if (!IsSafeForHidOrAudio(device, true, true, false)) {
            InterlockedIncrement(&g_drv.rejectedMsOrStorageCount);
            if (g_drv.p_AddDeviceComplete) {
                g_drv.p_AddDeviceComplete(device, STATUS_UNSUCCESSFUL);
            }
            return;
        }
        UsbAudio_AddDevice(device);
        return;
    }
    if (!AttachUsbDeviceInternal(device, true)) {
        __try {
            if (device && g_drv.p_AddDeviceComplete) {
                g_drv.p_AddDeviceComplete(device, STATUS_UNSUCCESSFUL);
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
}

static bool ColdBootHasInterruptIn(void* devNode) {
    if (!g_drv.p_GetEndpointDescriptor) return false;
    const UsbEndpointDescriptor* intr = NULL;
    __try {
        intr = g_drv.p_GetEndpointDescriptor(devNode, 0, USB_EP_TYPE_INTERRUPT, USB_DIR_IN);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        intr = NULL;
    }
    return intr != NULL && IsMemoryAddressValid(intr) &&
           intr->bLength >= sizeof(UsbEndpointDescriptor) &&
           intr->bDescriptorType == 5u &&
           (intr->bEndpointAddress & 0x80u) != 0u;
}

__declspec(align(128)) static UsbTrb g_coldCloseTrb;
static volatile LONG g_coldCloseDone = 0;
__declspec(align(128)) static UsbControlTrb g_coldCtrlTrb;
static volatile LONG g_coldCtrlPending = 0;
static volatile LONG g_coldCtrlStatus = 0;

static LONG OnColdCloseCompleteCb(void* /*trb*/, LONG /*status*/) {
    InterlockedExchange(&g_coldCloseDone, 1);
    DrainBtUsbdCallsFromDpc();
    return 0;
}

static LONG OnColdCtrlCompleteCb(void* /*trb*/, LONG status) {
    InterlockedExchange(&g_coldCtrlStatus, status);
    InterlockedExchange(&g_coldCtrlPending, 0);
    DrainBtUsbdCallsFromDpc();
    return 0;
}

// Lectura EP0 de solo lectura para comprobar la interfaz HCI en dispositivos
// cuyo bDeviceClass es 0x00 o compuesto. Usa su propio TRB aislado (nunca
// compite con g_drv.ctrlTrb durante hot-plug).
static bool ColdBootReadConfigDescriptor(void* devNode, u8* out, u16 cap) {
    if (!devNode || !out || cap < 9u || !g_drv.p_OpenDefaultEndpoint ||
        !g_drv.p_QueueAsyncTransfer) {
        return false;
    }
    if (InterlockedCompareExchange(&g_coldCtrlPending, 0, 0) != 0) {
        return false;
    }

    u32 ep = 0;
    const NTSTATUS st = g_drv.p_OpenDefaultEndpoint(devNode, &ep);
    if (!NT_SUCCESS(st) || ep == 0) {
        return false;
    }

    memset(&g_coldCtrlTrb, 0, sizeof(g_coldCtrlTrb));
    g_coldCtrlTrb.trb.endpoint      = ep;
    g_coldCtrlTrb.trb.savedEndpoint = ep;
    g_coldCtrlTrb.trb.buffer        = out;
    g_coldCtrlTrb.trb.length        = cap;
    g_coldCtrlTrb.trb.flags         = 1;
    g_coldCtrlTrb.trb.callback      = reinterpret_cast<u32>(OnColdCtrlCompleteCb);
    g_coldCtrlTrb.packet.bmRequestType = 0x80u;
    g_coldCtrlTrb.packet.bRequest      = 0x06u;
    g_coldCtrlTrb.packet.wValue        = BT_LE16(0x0200u);
    g_coldCtrlTrb.packet.wIndex        = BT_LE16(0u);
    g_coldCtrlTrb.packet.wLength       = BT_LE16(cap);

    InterlockedExchange(&g_coldCtrlStatus, 0);
    InterlockedExchange(&g_coldCtrlPending, 1);
    PostBtUsbdCall(BT_USBD_OP_QUEUE_RAW, devNode, &g_coldCtrlTrb, BT_USBD_TAG_NONE);

    DWORD elapsed = 0;
    while (InterlockedCompareExchange(&g_coldCtrlPending, 0, 0) != 0 && elapsed < 400u) {
        Sleep(5);
        elapsed += 5u;
    }
    const bool completed = (InterlockedCompareExchange(&g_coldCtrlPending, 0, 0) == 0);
    if (!completed) {
        if (g_drv.p_CancelAsyncTransfer) {
            PostBtUsbdCall(BT_USBD_OP_CANCEL_RAW, devNode, &g_coldCtrlTrb.trb, BT_USBD_TAG_NONE);
        }
        DWORD cancelWait = 0;
        while (InterlockedCompareExchange(&g_coldCtrlPending, 0, 0) != 0 && cancelWait < 200u) {
            Sleep(5);
            cancelWait += 5u;
        }
    }
    if (g_drv.p_CloseDefaultEndpoint) {
        memset(&g_coldCloseTrb, 0, sizeof(g_coldCloseTrb));
        g_coldCloseTrb.endpoint      = ep;
        g_coldCloseTrb.savedEndpoint = ep;
        g_coldCloseTrb.flags         = 1;
        g_coldCloseTrb.callback      = reinterpret_cast<u32>(OnColdCloseCompleteCb);
        InterlockedExchange(&g_coldCloseDone, 0);
        PostBtUsbdCall(BT_USBD_OP_CLOSE_DEFAULT_RAW, devNode, &g_coldCloseTrb, BT_USBD_TAG_NONE);
        DWORD closeWait = 0;
        while (InterlockedCompareExchange(&g_coldCloseDone, 0, 0) == 0 && closeWait < 400u) {
            Sleep(5);
            closeWait += 5u;
        }
    }
    return completed && InterlockedCompareExchange(&g_coldCtrlStatus, 0, 0) == 0 &&
           out[0] >= 9u && out[1] == 0x02u;
}

static bool IsColdBootBtCandidate(void* devNode, const UsbDeviceDescriptor* dd) {
    if (!devNode || !dd) return false;
    const u16 vid = BT_LE16(dd->idVendor);
    const u16 pid = BT_LE16(dd->idProduct);
    if (vid == 0x045Eu || dd->bDeviceClass == USB_CLASS_MASS_STORAGE) {
        return false;
    }
    if (HidUsb_IsDevice(devNode) || UsbAudio_IsDevice(devNode) || UsbFilter_IsKnownGamepadVid(vid)) {
        return false;
    }

    const bool directHci = (dd->bDeviceClass == 0xE0u && dd->bDeviceSubClass == 0x01u &&
                            dd->bDeviceProtocol == 0x01u);
    if (directHci) {
        return ColdBootHasInterruptIn(devNode);
    }

    // bDeviceClass=0x00 / composite: solo consultar EP0 para adaptadores BT
    // conocidos; nunca abrir EP0 sobre mandos ni dispositivos activos.
    if (!IsKnownBtAdapter(vid, pid)) {
        return false;
    }

    __declspec(align(128)) static u8 cfg[256];
    if (!ColdBootReadConfigDescriptor(devNode, cfg, sizeof(cfg))) {
        return false;
    }
    const u16 total = static_cast<u16>(cfg[2] | (static_cast<u16>(cfg[3]) << 8));
    u16 limit = (total < sizeof(cfg)) ? total : static_cast<u16>(sizeof(cfg));
    for (u16 off = 9u; off + 9u <= limit; ) {
        const u8 len = cfg[off];
        const u8 type = cfg[off + 1];
        if (len < 2u || static_cast<u32>(off) + len > limit) break;
        if (type == 0x04u && len >= 9u &&
            cfg[off + 5] == 0xE0u && cfg[off + 6] == 0x01u && cfg[off + 7] == 0x01u) {
            return ColdBootHasInterruptIn(devNode);
        }
        off = static_cast<u16>(off + len);
    }
    return false;
}

static void* FindColdBootBtNodeInHub(void* hubNode, u32 ctrlIdx, int depth, u32& outPort, int& outDepth) {
    if (!hubNode || !g_drv.p_GetPortDeviceNode || !g_drv.p_GetDeviceDescriptor) {
        return NULL;
    }
    for (u32 port = 0u; port < 8u; ++port) {
        void* devNode = NULL;
        __try {
            devNode = g_drv.p_GetPortDeviceNode(hubNode, port);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            devNode = NULL;
        }
        if (!devNode || !IsMemoryAddressValid(devNode)) {
            continue;
        }
        const UsbDeviceDescriptor* dd = NULL;
        __try {
            dd = g_drv.p_GetDeviceDescriptor(devNode);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            dd = NULL;
        }
        if (!dd || !IsMemoryAddressValid(dd) ||
            dd->bLength < sizeof(UsbDeviceDescriptor) || dd->bDescriptorType != 1u) {
            LogInfo("[BT-COLD] Nodo sin desc c=%u p=%u d=%d ptr=0x%08X",
                    static_cast<unsigned>(ctrlIdx),
                    static_cast<unsigned>(port),
                    depth,
                    reinterpret_cast<unsigned>(devNode));
            continue;
        }
        const u16 vid = BT_LE16(dd->idVendor);
        const u16 pid = BT_LE16(dd->idProduct);
        LogInfo("[BT-COLD] Nodo c=%u p=%u d=%d: VID=0x%04X PID=0x%04X cls=0x%02X/%02X/%02X",
                static_cast<unsigned>(ctrlIdx),
                static_cast<unsigned>(port),
                depth,
                static_cast<unsigned>(vid),
                static_cast<unsigned>(pid),
                static_cast<unsigned>(dd->bDeviceClass),
                static_cast<unsigned>(dd->bDeviceSubClass),
                static_cast<unsigned>(dd->bDeviceProtocol));

        // Recorrer hubs USB (0x09) hasta profundidad 3 usando UsbdGetPortDeviceNode(hubNode, port),
        // sin resetear hubs ni tocar dispositivos 0x045E o clase 0x08 (Mass Storage).
        if (dd->bDeviceClass == 0x09u && depth < 3) {
            void* sub = FindColdBootBtNodeInHub(devNode, ctrlIdx, depth + 1, outPort, outDepth);
            if (sub != NULL) {
                return sub;
            }
            continue;
        }
        if (vid == 0x045Eu || dd->bDeviceClass == USB_CLASS_MASS_STORAGE) {
            continue;
        }
        if (IsColdBootBtCandidate(devNode, dd)) {
            outPort  = port;
            outDepth = depth;
            return devNode;
        }
    }
    return NULL;
}

static void SetDriverLastError(u32 status, const char* fmt, ...) {
    InterlockedExchange(&g_drv.lastBulkOutUsbdStatus, static_cast<LONG>(status));
    if (!fmt) {
        return;
    }
    if (g_drv.lockInit) {
        EnterCriticalSection(&g_drv.lock);
        va_list ap;
        va_start(ap, fmt);
        _vsnprintf(g_drv.lastErrorText, sizeof(g_drv.lastErrorText) - 1, fmt, ap);
        va_end(ap);
        g_drv.lastErrorText[sizeof(g_drv.lastErrorText) - 1] = '\0';
        LeaveCriticalSection(&g_drv.lock);
    }
}

// Re-enumeracion segura de puertos OHCI: SOLO puertos con dispositivo conectado
// pero deshabilitado (CCS=1, PES=0). Nunca toca puertos activos (Wi-Fi/HDD/Kinect)
// ni corta corriente (nunca ClearPortPower). Es el subconjunto seguro de la idea
// de BT360, SIN UsbdPowerDown/UsbdDriverEntry ni parches de kernel.
static inline u32 BtOhciBswap32(u32 v) {
    return ((v & 0x000000FFu) << 24) | ((v & 0x0000FF00u) << 8) |
           ((v & 0x00FF0000u) >> 8)  | ((v & 0xFF000000u) >> 24);
}

static void ReenumerateDisabledOhciPortsOnce() {
    const WORD build = (IsMemoryAddressValid(XboxKrnlVersion) ? XboxKrnlVersion->Build : 0);
    if (build != 17559u) {
        return;
    }
    static const u32 kBases[2]  = { 0x7FEA3000u, 0x7FEA5000u };
    static const u32 kCounts[2] = { 4u, 5u };
    int resetCount = 0;
    for (int c = 0; c < 2; ++c) {
        volatile u32* regs = reinterpret_cast<volatile u32*>(static_cast<unsigned>(kBases[c] + 0x54u));
        for (u32 p = 0; p < kCounts[c]; ++p) {
            u32 stLe = 0;
            __try {
                stLe = BtOhciBswap32(regs[p]);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                continue;
            }
            const bool ccs = ((stLe & 0x00000001u) != 0u); // CurrentConnectStatus
            const bool pes = ((stLe & 0x00000002u) != 0u); // PortEnableStatus
            if (ccs && !pes) {
                LogInfo("[BT-COLD] OHCI%d P%u conectado pero deshabilitado (st=0x%08X); SetPortReset seguro.",
                        c, static_cast<unsigned>(p + 1u), static_cast<unsigned>(stLe));
                __try {
                    regs[p] = BtOhciBswap32(0x00000010u); // SetPortReset; NUNCA ClearPortPower
                    __sync();
                } __except (EXCEPTION_EXECUTE_HANDLER) {
                    // Nunca propagar; es un acceso MMIO de mejor esfuerzo.
                }
                ++resetCount;
            }
        }
    }
    if (resetCount > 0) {
        Sleep(80);
        LogInfo("[BT-COLD] Re-enumeracion OHCI segura: %d puerto(s) reactivado(s); Wi-Fi/HDD intactos.",
                resetCount);
    } else {
        LogInfo("[BT-COLD] Ningun puerto OHCI deshabilitado pendiente.");
    }
}

// Reset dirigido SOLO al puerto donde se vio el dongle por ultima vez.
// No recorre otros puertos ni toca Wi-Fi/almacenamiento.
static void ResetColdPortOnce() {
#ifdef _XBOX
    if (InterlockedCompareExchange(&g_drv.coldPortValid, 0, 0) == 0 ||
        InterlockedCompareExchange(&g_drv.coldPortResetDone, 0, 0) != 0) {
        return;
    }
    static const u32 kBases[2]  = { 0x7FEA3000u, 0x7FEA5000u };
    static const u32 kCounts[2] = { 4u, 5u };
    const u8 c = g_drv.coldCtrl;
    const u8 p = g_drv.coldPort;
    if (c > 1u || p >= kCounts[c]) {
        InterlockedExchange(&g_drv.coldPortResetDone, 1);
        return;
    }
    volatile u32* regs = reinterpret_cast<volatile u32*>(static_cast<unsigned>(kBases[c] + 0x54u));
    u32 stLe = 0;
    __try {
        stLe = BtOhciBswap32(regs[p]);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        InterlockedExchange(&g_drv.coldPortResetDone, 1);
        return;
    }
    LogInfo("[BT-COLD] Reset dirigido c=%u p=%u st=0x%08X (solo ese puerto).",
            static_cast<unsigned>(c), static_cast<unsigned>(p), static_cast<unsigned>(stLe));
    __try {
        // SetPortPower: solo este puerto; nunca ClearPortPower.
        if ((stLe & 0x00000100u) == 0u) {
            regs[p] = BtOhciBswap32(0x00000100u);
            __sync();
            Sleep(80);
        }
        regs[p] = BtOhciBswap32(0x00000010u); // SetPortReset
        __sync();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        // Mejor esfuerzo.
    }
    Sleep(80);
    InterlockedExchange(&g_drv.coldPortResetDone, 1);
    LogInfo("[BT-COLD] Reset dirigido completado; esperando enumeracion.");
#endif
}

// Reset de puerto del ROOT HUB por peticion estandar USB (SET_FEATURE PORT_RESET
// al hub), no por registros OHCI. Fuerza re-enumeracion del dongle sin tocar
// otros puertos (Wi-Fi/unidad USB).
__declspec(align(128)) static UsbControlTrb s_hubResetTrb;
static volatile LONG g_hubPortResetDone = 0;
static LONG OnHubPortResetCompleteCb(void* /*trb*/, LONG status) {
    InterlockedExchange(&g_hubPortResetDone, (status == 0) ? 1 : -1);
    DrainBtUsbdCallsFromDpc();
    return 0;
}

static bool ResetRootHubPortUsbd(void* rootHub, u32 port) {
#ifdef _XBOX
    if (!rootHub || !g_drv.p_OpenDefaultEndpoint || !g_drv.p_QueueAsyncTransfer) return false;
    memset(&s_hubResetTrb, 0, sizeof(s_hubResetTrb));
    NTSTATUS st = g_drv.p_OpenDefaultEndpoint(rootHub, &s_hubResetTrb.trb.endpoint);
    if (!NT_SUCCESS(st) || s_hubResetTrb.trb.endpoint == 0) {
        LogInfo("[BT-COLD] Root hub EP0 no disponible (st=0x%08X).", static_cast<unsigned>(st));
        return false;
    }
    s_hubResetTrb.packet.bmRequestType = 0x23u; // class, other, host->device
    s_hubResetTrb.packet.bRequest      = 0x03u; // SET_FEATURE
    s_hubResetTrb.packet.wValue        = BT_LE16(0x0004u); // PORT_RESET
    s_hubResetTrb.packet.wIndex        = BT_LE16(static_cast<u16>(port + 1u));
    s_hubResetTrb.packet.wLength       = 0u;
    s_hubResetTrb.trb.buffer        = NULL;
    s_hubResetTrb.trb.length        = 0;
    s_hubResetTrb.trb.flags         = 1;
    s_hubResetTrb.trb.callback      = reinterpret_cast<u32>(OnHubPortResetCompleteCb);
    s_hubResetTrb.trb.savedEndpoint = s_hubResetTrb.trb.endpoint;
    InterlockedExchange(&g_hubPortResetDone, 0);
    PostBtUsbdCall(BT_USBD_OP_QUEUE_RAW, rootHub, &s_hubResetTrb, BT_USBD_TAG_NONE);
    const DWORD t0 = GetTickCount();
    while (InterlockedCompareExchange(&g_hubPortResetDone, 0, 0) == 0 &&
           (GetTickCount() - t0) < 800u) {
        Sleep(10);
    }
    if (InterlockedCompareExchange(&g_hubPortResetDone, 0, 0) == 0 && g_drv.p_CancelAsyncTransfer) {
        PostBtUsbdCall(BT_USBD_OP_CANCEL_RAW, rootHub, &s_hubResetTrb.trb, BT_USBD_TAG_NONE);
        for (int w = 0; w < 20 && InterlockedCompareExchange(&g_hubPortResetDone, 0, 0) == 0; ++w) {
            Sleep(5);
        }
    }
    return InterlockedCompareExchange(&g_hubPortResetDone, 0, 0) > 0;
#else
    (void)rootHub; (void)port;
    return false;
#endif
}

static bool SendHciCommandAndWaitComplete(
    u16 opcode, const u8* params, u8 paramLen,
    u8* outEvt, u16& outEvtLen, DWORD timeoutMs);

static void ResetAclTxQueues();

static void RecoverHciOnce() {
#ifdef _XBOX
    if (!g_drv.device) return;
    const DWORD now = GetTickCount();
    if (g_drv.lastRecoverTick != 0 && (now - g_drv.lastRecoverTick) < 5000u) return;
    g_drv.lastRecoverTick = now;
    LogInfo("[BT-RECOVER] Timeouts/scan fallido: reiniciando HCI y stack (sin tocar USB).");
    __try {
        g_drv.btStack.CancelOrDisconnect();
        u8 evt[kHciEvtMaxBytes];
        u16 evtLen = 0;
        SendHciCommandAndWaitComplete(HCI_OP_RESET_CTRL, NULL, 0, evt, evtLen, 1200);
        g_drv.btStack.Reset();
        g_drv.btStack.ResetHidState();
        BtHid_Reset();
        ResetAclTxQueues();
        InterlockedExchange(&g_drv.scanning, 0);
        InterlockedExchange(&g_drv.lastInquiryTimedOut, 0);
        InterlockedExchange(&g_drv.bulkOutFailStreak, 0);
        if (g_drv.lockInit) {
            EnterCriticalSection(&g_drv.lock);
            g_drv.adapterInfo.hciReady = false;
            LeaveCriticalSection(&g_drv.lock);
        }
        InterlockedExchange(&g_drv.stage, USB_STAGE_HCI_INIT);
        InterlockedExchange(&g_drv.adapterChangedForUi, 1);
        LogInfo("[BT-RECOVER] HCI reiniciado; re-inicializando controlador antes de aceptar trafico.");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LogError("[BT-RECOVER] Excepcion: 0x%08X", static_cast<unsigned>(GetExceptionCode()));
    }
#endif
}

static bool ProbeAndAttachColdBootDongle() {
    if (g_drv.device != NULL) {
        return true;
    }
    if (InterlockedCompareExchange(&g_drv.coldBootProbeActive, 1, 0) != 0) {
        return false;
    }
    if (!g_drv.p_GetRootHubDeviceNode || !g_drv.p_GetPortDeviceNode || !g_drv.p_GetDeviceDescriptor) {
        InterlockedExchange(&g_drv.coldBootProbeActive, 0);
        return false;
    }

    void* btNode = NULL;
    u32 foundCtrl = 0u;
    u32 foundPort = 0u;
    int foundDepth = 0;

    void* seenRoots[4];
    int seenRootCount = 0;
    for (u32 ctrlIdx = 0u; ctrlIdx < 4u; ++ctrlIdx) {
        void* rootHub = NULL;
        __try {
            rootHub = g_drv.p_GetRootHubDeviceNode(ctrlIdx);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            rootHub = NULL;
        }
        if (!rootHub || !IsMemoryAddressValid(rootHub)) {
            if (ctrlIdx < 2u) {
                LogInfo("[BT-COLD] RootHub c=%u -> 0x00000000", static_cast<unsigned>(ctrlIdx));
            }
            continue;
        }
        bool dupRoot = false;
        for (int r = 0; r < seenRootCount; ++r) {
            if (seenRoots[r] == rootHub) {
                dupRoot = true;
                break;
            }
        }
        if (dupRoot) {
            continue;
        }
        if (seenRootCount < 4) {
            seenRoots[seenRootCount++] = rootHub;
        }
        LogInfo("[BT-COLD] RootHub c=%u -> 0x%08X",
                static_cast<unsigned>(ctrlIdx),
                reinterpret_cast<unsigned>(rootHub));
        btNode = FindColdBootBtNodeInHub(rootHub, ctrlIdx, 0, foundPort, foundDepth);
        if (btNode != NULL) {
            foundCtrl = ctrlIdx;
            break; // Detener recorrido al localizar el primer nodo BT 0xE0/01/01
        }
    }

    if (!btNode) {
        InterlockedExchange(&g_drv.coldBootProbeActive, 0);
        return false;
    }

    LogInfo("[BT-COLD] BT dongle 0xE0/01/01 found at (c=%u, p=%u, d=%d).",
            static_cast<unsigned>(foundCtrl),
            static_cast<unsigned>(foundPort),
            foundDepth);

    if (foundDepth == 0) {
        g_drv.coldCtrl = static_cast<u8>(foundCtrl);
        g_drv.coldPort = static_cast<u8>(foundPort);
        InterlockedExchange(&g_drv.coldPortValid, 1);
    }

    // Step 1 (surgical): reset ONLY the verified BT dongle node via UsbdResetDevice@758.
    // Never touches VID 0x045E, Mass Storage (0x08), root hubs, or OHCI registers.
    // Antes solo se podia resetear UNA vez en toda la vida del plugin: si el primer
    // reset llegaba demasiado pronto al arranque (ABadAvatar) el dongle nunca se
    // volvia a detectar y habia que desconectarlo y reconectarlo a mano. Ahora se
    // reintenta, con una espera de 4 s entre intentos y un maximo de 20.
    {
        static DWORD s_lastColdResetMs = 0u;
        static u32   s_coldResetCount  = 0u;
        const DWORD nowResetMs = GetTickCount();
        const bool resetDue = (g_drv.p_ResetDevice != NULL) &&
                              (s_coldResetCount == 0u ||
                               (nowResetMs - s_lastColdResetMs) >= 4000u) &&
                              (s_coldResetCount < 20u);
        if (g_drv.device == NULL && resetDue) {
            s_lastColdResetMs = nowResetMs;
            ++s_coldResetCount;
            InterlockedExchange(&g_drv.coldBootResetIssued, 1);
        NTSTATUS rstSt = STATUS_UNSUCCESSFUL;
        LogInfo("[BT-COLD] Issuing surgical UsbdResetDevice on verified BT node (c=%u, p=%u, d=%d, intento %u)...",
                static_cast<unsigned>(foundCtrl),
                static_cast<unsigned>(foundPort),
                foundDepth,
                static_cast<unsigned>(s_coldResetCount));
        __try {
            rstSt = ResetDeviceSerialized(btNode);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            rstSt = STATUS_UNSUCCESSFUL;
        }
        LogInfo("[BT-COLD] UsbdResetDevice returned st=0x%08X; waiting for AddDevice...",
                static_cast<unsigned>(rstSt));
        const DWORD waitStart = GetTickCount();
        while (g_drv.device == NULL &&
               InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) == 0 &&
               (GetTickCount() - waitStart) < 2000u) {
            Sleep(50);
        }
        if (g_drv.device != NULL) {
            LogInfo("[BT-COLD] Cold-boot BT dongle attached cleanly via UsbdResetDevice.");
            InterlockedExchange(&g_drv.coldBootProbeActive, 0);
            return true;
        }
        }
    }

    // Step 2 (fallback): solo si el reset oficial no produjo un AddDevice se
    // intenta el Attach directo sobre el nodo ya enumerado. Hacerlo antes del
    // reset podia dejar el EP0/interfaz en un estado parcial y romper el
    // HCI_Reset de cualquier dongle en arranque en frio. Se reintenta en cada
    // sondeo para no perder soporte de ABadAvatar/XeUnshackle cuando el reset
    // no dispara AddDevice.
    {
        static u32 s_directAttachTries = 0u;
        if (g_drv.device == NULL && s_directAttachTries < 60u) {
            ++s_directAttachTries;
            LogInfo("[BT-COLD] Trying direct attach fallback on BT node (intento %u)...",
                    static_cast<unsigned>(s_directAttachTries));
            if (AttachUsbDeviceInternal(btNode, false)) {
                LogInfo("[BT-COLD] Direct attach fallback OK: cold-boot dongle initialized.");
                InterlockedExchange(&g_drv.coldBootProbeActive, 0);
                return true;
            }
        }
    }

    InterlockedExchange(&g_drv.coldBootProbeActive, 0);
    return g_drv.device != NULL;
}

static void UsbdRemoveDeviceCb(void* device) {
    __try {
        if (AmpJack_IsDevice(device)) {
            AmpJack_RemoveDevice(device);
            return;
        }
        if (HidUsb_IsDevice(device)) {
            HidUsb_RemoveDevice(device);
            return;
        }
        if (UsbAudio_IsDevice(device)) {
            UsbAudio_RemoveDevice(device);
            return;
        }
        if (!device || device != g_drv.device) {
            if (device && g_drv.p_RemoveDeviceComplete) {
                g_drv.p_RemoveDeviceComplete(device);
            }
            return;
        }
        if (InterlockedCompareExchange(&g_drv.removing, 1, 0) != 0) {
            return;
        }
        InterlockedExchange(&g_drv.stage, USB_STAGE_REMOVING);
        InterlockedExchange(&g_drv.scanning, 0);
        // Cancelar TRBs activos en DPC; el reset de btStack/BtHid y cierre de
        // endpoints se ejecutan de forma segura en WorkerThreadLoop (sin mutar
        // estado compartido en DISPATCH_LEVEL).
        if (g_drv.p_CancelAsyncTransfer) {
            if (InterlockedCompareExchange(&g_drv.ctrlPending, 0, 0) != 0) {
                g_drv.p_CancelAsyncTransfer(&g_drv.ctrlTrb.trb);
            }
            if (InterlockedCompareExchange(&g_drv.intrArmed, 0, 0) != 0 && g_drv.intrTrb.endpoint != 0) {
                g_drv.p_CancelAsyncTransfer(&g_drv.intrTrb);
            }
            if (InterlockedCompareExchange(&g_drv.bulkInArmed, 0, 0) != 0 && g_drv.bulkInHandle != 0) {
                g_drv.p_CancelAsyncTransfer(&g_drv.bulkInTrb);
            }
            if (InterlockedCompareExchange(&g_drv.bulkOutSlotBusy[0], 0, 0) != 0) {
                g_drv.p_CancelAsyncTransfer(GetBulkOutTrb(0));
            }
            if (InterlockedCompareExchange(&g_drv.bulkOutSlotBusy[1], 0, 0) != 0) {
                g_drv.p_CancelAsyncTransfer(GetBulkOutTrb(1));
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_drv.device = NULL;
        InterlockedExchange(&g_drv.removing, 0);
        InterlockedExchange(&g_drv.deviceAttachLock, 0);
        if (device && g_drv.p_RemoveDeviceComplete) {
            g_drv.p_RemoveDeviceComplete(device);
        }
    }
}

// Envío de comando HCI sobre EP0 Control (Contexto pasivo en hilo HCI, timeout acotado)
// El EP0 (ctrlTrb) es UNICO: dos hilos (worker BT y bucle principal/Manager) que
// envien comandos a la vez pueden cancelar la transferencia del otro al agotar el
// timeout. Con varios dispositivos BT los comandos son mas frecuentes (SSP, link
// policy, create connection, auth...) y esa carrera tumbaba la pila. Se serializa
// toda la transaccion EP0 con un critical section.
static CRITICAL_SECTION g_hciCmdCs;
static volatile LONG    g_hciCmdCsState = 0;
static void EnsureHciCmdCs() {
    if (InterlockedCompareExchange(&g_hciCmdCsState, 1, 0) == 0) {
        InitializeCriticalSection(&g_hciCmdCs);
        InterlockedExchange(&g_hciCmdCsState, 2);
    } else {
        for (int i = 0; i < 2000 && InterlockedCompareExchange(&g_hciCmdCsState, 0, 0) == 1; ++i) {
            Sleep(1);
        }
    }
}

static bool SubmitHciCommandEp0Inner(u16 opcode, const u8* params, u8 paramLen, DWORD timeoutMs) {
    __try {
        if (!g_drv.device || g_drv.ctrlTrb.trb.endpoint == 0 ||
            !g_drv.p_QueueAsyncTransfer ||
            InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
            InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0) {
            return false;
        }
        if (static_cast<int>(paramLen) > 255) {
            return false;
        }

        // Esperar brevemente si EP0 sigue pendiente de una transferencia anterior
        DWORD spin = 0;
        while (InterlockedCompareExchange(&g_drv.ctrlPending, 0, 0) != 0 && spin < 250) {
            Sleep(10);
            spin += 10;
        }
        if (InterlockedCompareExchange(&g_drv.ctrlPending, 0, 0) != 0) {
            if (g_drv.p_CancelAsyncTransfer) {
                PostBtUsbdCall(BT_USBD_OP_CANCEL_BT, g_drv.device, &g_drv.ctrlTrb.trb, BT_USBD_TAG_NONE);
            }
            for (DWORD cw = 0; cw < 500u && InterlockedCompareExchange(&g_drv.ctrlPending, 0, 0) != 0; cw += 10u) {
                Sleep(10);
            }
            if (InterlockedCompareExchange(&g_drv.ctrlPending, 0, 0) != 0) {
                LogError("[BT] EP0 ctrl sigue pendiente tras CancelAsyncTransfer; omitiendo reuso de TRB.");
                return false;
            }
        }

        // Formato HCI Command Packet en wire Little-Endian: [OpLo, OpHi, ParamLen, Params...]
        g_drv.cmdBuf[0] = static_cast<u8>(opcode & 0xFFu);
        g_drv.cmdBuf[1] = static_cast<u8>((opcode >> 8) & 0xFFu);
        g_drv.cmdBuf[2] = paramLen;
        if (paramLen > 0 && params) {
            memcpy(&g_drv.cmdBuf[3], params, paramLen);
        }
        const u16 totalLen = static_cast<u16>(3u + paramLen);

        g_drv.ctrlTrb.packet.bmRequestType = 0x20u; // Host->Dev | Class | Interface
        g_drv.ctrlTrb.packet.bRequest      = 0x00u;
        g_drv.ctrlTrb.packet.wValue        = BT_LE16(0u);
        g_drv.ctrlTrb.packet.wIndex        = BT_LE16(0u);
        g_drv.ctrlTrb.packet.wLength       = BT_LE16(totalLen);

        g_drv.ctrlTrb.trb.buffer        = g_drv.cmdBuf;
        g_drv.ctrlTrb.trb.length        = totalLen;
        g_drv.ctrlTrb.trb.flags         = 1;
        g_drv.ctrlTrb.trb.callback      = reinterpret_cast<u32>(OnControlCompleteCb);
        g_drv.ctrlTrb.trb.savedEndpoint = g_drv.ctrlTrb.trb.endpoint;

        InterlockedExchange(&g_drv.ctrlStatus, 0);
        InterlockedExchange(&g_drv.ctrlPending, 1);
        if (!PostBtUsbdCall(BT_USBD_OP_QUEUE_BT, g_drv.device, &g_drv.ctrlTrb, BT_USBD_TAG_CTRL)) {
            InterlockedExchange(&g_drv.ctrlPending, 0);
            return false;
        }

        DWORD elapsed = 0;
        while (InterlockedCompareExchange(&g_drv.ctrlPending, 0, 0) != 0 && elapsed < timeoutMs) {
            if (InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
                InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0) {
                return false;
            }
            Sleep(10);
            elapsed += 10;
        }

        if (InterlockedCompareExchange(&g_drv.ctrlPending, 0, 0) != 0) {
            if (g_drv.p_CancelAsyncTransfer && g_drv.device) {
                PostBtUsbdCall(BT_USBD_OP_CANCEL_BT, g_drv.device, &g_drv.ctrlTrb.trb, BT_USBD_TAG_NONE);
            }
            for (DWORD cw = 0; cw < 500u && InterlockedCompareExchange(&g_drv.ctrlPending, 0, 0) != 0; cw += 10u) {
                Sleep(10);
            }
            return false;
        }

        return InterlockedCompareExchange(&g_drv.ctrlStatus, 0, 0) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        InterlockedExchange(&g_drv.ctrlPending, 0);
        return false;
    }
}

static bool SubmitHciCommandEp0(u16 opcode, const u8* params, u8 paramLen, DWORD timeoutMs) {
    EnsureHciCmdCs();
    EnterCriticalSection(&g_hciCmdCs);
    const bool ok = SubmitHciCommandEp0Inner(opcode, params, paramLen, timeoutMs);
    LeaveCriticalSection(&g_hciCmdCs);
    return ok;
}

// Limpia un posible toggle DATA0/DATA1 atascado en EP Interrupt IN tras warm reboot/reset USB
static bool SubmitClearEndpointHalt(u8 epAddr) {
    if (epAddr == 0u) return false;
    __try {
        if (!g_drv.device || g_drv.ctrlTrb.trb.endpoint == 0 ||
            !g_drv.p_QueueAsyncTransfer ||
            InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
            InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0) {
            return false;
        }
        for (DWORD sp = 0; sp < 250u && InterlockedCompareExchange(&g_drv.ctrlPending, 0, 0) != 0; sp += 10u) {
            Sleep(10);
        }
        if (InterlockedCompareExchange(&g_drv.ctrlPending, 0, 0) != 0) {
            return false;
        }

        g_drv.ctrlTrb.packet.bmRequestType = 0x02u; // Host->Dev | Standard | Endpoint
        g_drv.ctrlTrb.packet.bRequest      = 0x01u; // CLEAR_FEATURE
        g_drv.ctrlTrb.packet.wValue        = BT_LE16(0u); // ENDPOINT_HALT
        g_drv.ctrlTrb.packet.wIndex        = BT_LE16(static_cast<u16>(epAddr));
        g_drv.ctrlTrb.packet.wLength       = BT_LE16(0u);

        g_drv.ctrlTrb.trb.buffer        = NULL;
        g_drv.ctrlTrb.trb.length        = 0;
        g_drv.ctrlTrb.trb.flags         = 1;
        g_drv.ctrlTrb.trb.callback      = reinterpret_cast<u32>(OnControlCompleteCb);
        g_drv.ctrlTrb.trb.savedEndpoint = g_drv.ctrlTrb.trb.endpoint;

        InterlockedExchange(&g_drv.ctrlStatus, 0);
        InterlockedExchange(&g_drv.ctrlPending, 1);
        if (!PostBtUsbdCall(BT_USBD_OP_QUEUE_BT, g_drv.device, &g_drv.ctrlTrb, BT_USBD_TAG_CTRL)) {
            InterlockedExchange(&g_drv.ctrlPending, 0);
            return false;
        }

        for (DWORD el = 0; el < 600u && InterlockedCompareExchange(&g_drv.ctrlPending, 0, 0) != 0; el += 10u) {
            if (InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
                InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0) {
                return false;
            }
            Sleep(10);
        }
        if (InterlockedCompareExchange(&g_drv.ctrlPending, 0, 0) != 0) {
            if (g_drv.p_CancelAsyncTransfer && g_drv.device) {
                PostBtUsbdCall(BT_USBD_OP_CANCEL_BT, g_drv.device, &g_drv.ctrlTrb.trb, BT_USBD_TAG_NONE);
            }
            for (DWORD cw = 0; cw < 500u && InterlockedCompareExchange(&g_drv.ctrlPending, 0, 0) != 0; cw += 10u) {
                Sleep(10);
            }
            return false;
        }
        return InterlockedCompareExchange(&g_drv.ctrlStatus, 0, 0) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

static LONGLONG GetPerfFreq() {
    LARGE_INTEGER f;
    f.QuadPart = 0;
    if (!QueryPerformanceFrequency(&f) || f.QuadPart <= 0) {
        return 50000000LL;
    }
    return f.QuadPart;
}

static LONGLONG GetPerfNow() {
    LARGE_INTEGER c;
    c.QuadPart = 0;
    QueryPerformanceCounter(&c);
    return c.QuadPart;
}

static void AppendAudioToStage(int targetSampleRate, int wantShorts = 2048) {
    if (g_drv.audioCapture == NULL) {
        return;
    }
    int availShorts = (kPcmStageCap - g_drv.pcmStageShorts) & ~1;
    if (availShorts < 2) {
        return;
    }
    if (wantShorts < 2) return;
    if (wantShorts > availShorts) wantShorts = availShorts;

    if (g_drv.pcmStageShorts < 0) g_drv.pcmStageShorts = 0;
    if (targetSampleRate == 48000) {
        size_t toRead = static_cast<size_t>((wantShorts < 2048) ? wantShorts : 2048);
        size_t got = g_drv.audioCapture->ReadPcmStereo16(
            g_drv.pcmStage + g_drv.pcmStageShorts, toRead
        );
        g_drv.pcmStageShorts += static_cast<int>(got & ~static_cast<size_t>(1));
        return;
    }

    // Resampleo lineal 48000 Hz -> 44100 Hz (PCM 16-bit nativo estéreo)
    short inNative[1024];
    int maxInInt = (wantShorts * 48) / 44 + 8;
    if (maxInInt > 1024) maxInInt = 1024;
    if (maxInInt > availShorts) maxInInt = availShorts;
    size_t maxIn = static_cast<size_t>(maxInInt & ~1);
    size_t got = g_drv.audioCapture->ReadPcmStereo16(inNative, maxIn);
    int inFrames = static_cast<int>(got / 2u);
    if (inFrames <= 0) {
        return;
    }

    static const u32 kStep48To44 = 71332u; // (48000 << 16) / 44100 redondeado
    u32 phase = g_drv.resamplePhase;
    for (;;) {
        int idx = static_cast<int>(phase >> 16);
        if (idx >= inFrames || g_drv.pcmStageShorts + 2 > kPcmStageCap) {
            break;
        }
        int frac = static_cast<int>(phase & 0xFFFFu);
        int invF = 65536 - frac;

        short l0 = (idx == 0) ? g_drv.resamplePrevL : inNative[(idx - 1) * 2];
        short r0 = (idx == 0) ? g_drv.resamplePrevR : inNative[(idx - 1) * 2 + 1];
        short l1 = inNative[idx * 2];
        short r1 = inNative[idx * 2 + 1];

        int lOut = (static_cast<int>(l0) * invF + static_cast<int>(l1) * frac) >> 16;
        int rOut = (static_cast<int>(r0) * invF + static_cast<int>(r1) * frac) >> 16;
        if (lOut > 32767) lOut = 32767;
        if (lOut < -32768) lOut = -32768;
        if (rOut > 32767) rOut = 32767;
        if (rOut < -32768) rOut = -32768;

        g_drv.pcmStage[g_drv.pcmStageShorts++] = static_cast<short>(lOut);
        g_drv.pcmStage[g_drv.pcmStageShorts++] = static_cast<short>(rOut);
        phase += kStep48To44;
    }

    g_drv.resamplePrevL = inNative[(inFrames - 1) * 2];
    g_drv.resamplePrevR = inNative[(inFrames - 1) * 2 + 1];
    const u32 consumedPhase = static_cast<u32>(inFrames) << 16;
    g_drv.resamplePhase = (phase >= consumedPhase) ? (phase - consumedPhase) : 0u;
}

// Only trim capture ring on genuine overflow (e.g. after a title switch/loading stall),
// never during normal playback — eliminates mid-stream clicks/pops (latTrim=0 normally).
static u32 CaptureHighWatermarkFrames() {
    return (InterlockedCompareExchange(&g_audioLowLatency, 0, 0) != 0)
        ? 3072u   // ~64 ms overflow watermark in low-latency mode
        : 6144u;  // ~128 ms overflow watermark in quality mode
}

static u32 CaptureTargetFrames() {
    return (InterlockedCompareExchange(&g_audioLowLatency, 0, 0) != 0)
        ? 1024u   // ~21 ms target after overflow
        : 2048u;  // ~43 ms target after overflow
}

static int PcmStageSoftCapShorts() {
    return (InterlockedCompareExchange(&g_audioLowLatency, 0, 0) != 0)
        ? 4096
        : 6144;
}

static void TrimCaptureBacklog() {
    if (g_drv.audioCapture == NULL) {
        return;
    }
    u32 buffered = g_drv.audioCapture->GetBufferedFrames();
    if (buffered <= CaptureHighWatermarkFrames()) {
        return;
    }
    const u32 targetFrames = CaptureTargetFrames();
    u32 drop = buffered - targetFrames;
    short tmp[512];
    while (drop > 0) {
        const u32 chunkFrames = (drop < 256u) ? drop : 256u;
        const size_t got = g_drv.audioCapture->ReadPcmStereo16(tmp, chunkFrames * 2u);
        if (got < 2u) {
            break;
        }
        drop -= static_cast<u32>(got / 2u);
        ++g_drv.a2dpLatencyTrims;
    }
}

static void TrimPcmStage() {
    const int softCap = PcmStageSoftCapShorts();
    int over = g_drv.pcmStageShorts - softCap;
    if (over < 2) {
        return;
    }
    over &= ~1;
    const int keep = g_drv.pcmStageShorts - over;
    if (keep > 0) {
        memmove(g_drv.pcmStage, g_drv.pcmStage + over,
                static_cast<size_t>(keep) * sizeof(short));
    }
    g_drv.pcmStageShorts = keep;
    ++g_drv.a2dpLatencyTrims;
}

static void FillTestToneToStage(int targetSampleRate, u32 dtMs) {
    const bool continuous = (InterlockedCompareExchange(&g_drv.testToneContinuous, 0, 0) != 0);
    LONG rem = InterlockedCompareExchange(&g_drv.testToneRemainingSamples, 0, 0);
    if (!continuous && rem <= 0) {
        return;
    }

    // Drenar PCM real mientras dura el tono para no acumular atraso
    if (g_drv.audioCapture != NULL) {
        short discardBuf[512];
        for (int d = 0; d < 16; ++d) {
            if (g_drv.audioCapture->ReadPcmStereo16(discardBuf, 512) < 512u) {
                break;
            }
        }
    }

    int availFrames = (kPcmStageCap - g_drv.pcmStageShorts) / 2;
    if (availFrames <= 0) {
        return;
    }

    int dtFrames = static_cast<int>((dtMs * static_cast<u32>(targetSampleRate)) / 1000u);
    if (g_drv.pcmStageShorts < 1280 && dtFrames < 640) {
        dtFrames = 640;
    }
    if (dtFrames > availFrames) dtFrames = availFrames;
    if (!continuous && dtFrames > static_cast<int>(rem)) dtFrames = static_cast<int>(rem);
    if (dtFrames <= 0) {
        return;
    }

    // Paso de fase 32 bits para onda senoidal pura de 440 Hz (amplitud 0.25 = 8192 PCM nativo PowerPC)
    const u32 step = (targetSampleRate == 44100) ? 42851751u : 39370534u;
    u32 phase = g_drv.testTonePhase;
    for (int i = 0; i < dtFrames; ++i) {
        double angle = static_cast<double>(phase) * (6.283185307179586 / 4294967296.0);
        int val = static_cast<int>(8192.0 * sin(angle));
        short s = static_cast<short>(val);
        g_drv.pcmStage[g_drv.pcmStageShorts++] = s;
        g_drv.pcmStage[g_drv.pcmStageShorts++] = s;
        phase += step;
    }
    g_drv.testTonePhase = phase;
    if (!continuous) {
        InterlockedExchangeAdd(&g_drv.testToneRemainingSamples, -dtFrames);
    }
}

static void RunSbcSelfTestOnce() {
    static bool s_done = false;
    if (s_done) {
        return;
    }
    s_done = true;

    SbcEncoder testEnc;
    testEnc.Configure(48000, 32, false);
    testEnc.Reset();

    short pcm[256];
    const u32 step = 39370534u; // 440 Hz @ 48 kHz
    u32 phase = 0u;
    u8 out[96];
    u16 fb = 0u;

    const LONGLONG freq = GetPerfFreq();
    const LONGLONG t0 = GetPerfNow();
    for (int iter = 0; iter < 2; ++iter) {
        for (int i = 0; i < 128; ++i) {
            double angle = static_cast<double>(phase) * (6.283185307179586 / 4294967296.0);
            short s = static_cast<short>(8192.0 * sin(angle));
            pcm[i * 2]     = s;
            pcm[i * 2 + 1] = s;
            phase += step;
        }
        fb = testEnc.EncodeFrameFromPcm16(pcm, out, sizeof(out));
    }
    const LONGLONG dtQpc = GetPerfNow() - t0;
    const unsigned encUs = static_cast<unsigned>((dtQpc * 1000000LL) / (freq * 2LL));

    short silence[256];
    memset(silence, 0, sizeof(silence));
    u8 silOut[96];
    testEnc.Reset();
    testEnc.EncodeFrameFromPcm16(silence, silOut, sizeof(silOut));
    testEnc.EncodeFrameFromPcm16(silence, silOut, sizeof(silOut));

    LogInfo("[BT-SBC-TEST] 440Hz amp=8192 -> len=%u encUs=%u/frame sbc=%02X %02X %02X %02X %02X %02X | Silencio sf=%02X %02X",
            static_cast<unsigned>(fb),
            encUs,
            static_cast<unsigned>(fb > 0u ? out[0] : 0u),
            static_cast<unsigned>(fb > 1u ? out[1] : 0u),
            static_cast<unsigned>(fb > 2u ? out[2] : 0u),
            static_cast<unsigned>(fb > 3u ? out[3] : 0u),
            static_cast<unsigned>(fb > 4u ? out[4] : 0u),
            static_cast<unsigned>(fb > 5u ? out[5] : 0u),
            static_cast<unsigned>(silOut[4]),
            static_cast<unsigned>(silOut[5]));
}

struct AclTxPacket { u16 len; u8 data[660]; };
static AclTxPacket g_hidTxQ[8];
static AclTxPacket g_audioTxQ[8];
static volatile LONG g_hidTxHead = 0, g_hidTxTail = 0;
static volatile LONG g_audioTxHead = 0, g_audioTxTail = 0;

static void ResetAclTxQueues() {
    InterlockedExchange(&g_hidTxHead, 0);
    InterlockedExchange(&g_hidTxTail, 0);
    InterlockedExchange(&g_audioTxHead, 0);
    InterlockedExchange(&g_audioTxTail, 0);
}

static bool EnqueueAcl(const u8* data, u16 len, bool audio) {
    if (!data || len == 0 || len > 660) return false;
    if (audio) {
        const LONG h = g_audioTxHead;
        const LONG t = InterlockedCompareExchange(&g_audioTxTail, 0, 0);
        __lwsync();
        if (((h + 1) & 7) == (t & 7)) return false; // cola audio llena: se descarta
        AclTxPacket& p = g_audioTxQ[h & 7];
        p.len = len;
        memcpy(p.data, data, len);
        __lwsync();
        InterlockedExchange(&g_audioTxHead, h + 1);
    } else {
        const LONG h = g_hidTxHead;
        const LONG t = InterlockedCompareExchange(&g_hidTxTail, 0, 0);
        __lwsync();
        if (((h + 1) & 7) == (t & 7)) return false; // cola HID llena: reintentar
        AclTxPacket& p = g_hidTxQ[h & 7];
        p.len = len;
        memcpy(p.data, data, len);
        __lwsync();
        InterlockedExchange(&g_hidTxHead, h + 1);
    }
    return true;
}

static bool SubmitAclPacketBulkOutInner(const u8* data, u16 len, bool asyncMode) {
    __try {
        if (!data || !IsMemoryAddressValid(data) || len == 0 || len > sizeof(g_drv.bulkTxBuf[0]) ||
            !g_drv.device || !IsMemoryAddressValid(g_drv.device) ||
            g_drv.bulkOutHandle == 0 || !g_drv.p_QueueAsyncTransfer ||
            InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
            InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0) {
            return false;
        }

        const LONGLONG perfFreq  = GetPerfFreq();
        const LONGLONG spin14Ms  = (perfFreq * 14LL) / 1000LL;
        const LONGLONG spin6Ms   = (perfFreq * 6LL) / 1000LL;
        const LONGLONG max600Ms  = (perfFreq * 600LL) / 1000LL;

        // Esperar únicamente si la transferencia Bulk OUT anterior sigue en vuelo (doble buffer asíncrono)
        if (InterlockedCompareExchange(&g_drv.bulkOutPending, 0, 0) != 0) {
            const LONGLONG preStart = GetPerfNow();
            while (InterlockedCompareExchange(&g_drv.bulkOutPending, 0, 0) != 0) {
                if (InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
                    InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0) {
                    return false;
                }
                LONGLONG el = GetPerfNow() - preStart;
                if (el >= max600Ms) break;
                if (el < spin14Ms) Sleep(0);
                else Sleep(1);
            }
            if (InterlockedCompareExchange(&g_drv.bulkOutPending, 0, 0) != 0) {
                if (g_drv.p_CancelAsyncTransfer) {
                    if (InterlockedCompareExchange(&g_drv.bulkOutSlotBusy[0], 0, 0) != 0) {
                        PostBtUsbdCall(BT_USBD_OP_CANCEL_BT, g_drv.device, GetBulkOutTrb(0), BT_USBD_TAG_NONE);
                    }
                    if (InterlockedCompareExchange(&g_drv.bulkOutSlotBusy[1], 0, 0) != 0) {
                        PostBtUsbdCall(BT_USBD_OP_CANCEL_BT, g_drv.device, GetBulkOutTrb(1), BT_USBD_TAG_NONE);
                    }
                }
                for (DWORD cw = 0; cw < 500u && InterlockedCompareExchange(&g_drv.bulkOutPending, 0, 0) != 0; cw += 10u) {
                    Sleep(10);
                }
                SetDriverLastError(0xC00000B5u, "Timeout Bulk OUT previo (len=%u)", static_cast<unsigned>(len));
                LogError("[BT-ACL-TX] Timeout Bulk OUT previo USBD_STATUS=0xC00000B5 (len=%u, busy=%ld/%ld).",
                         static_cast<unsigned>(len),
                         InterlockedCompareExchange(&g_drv.bulkOutSlotBusy[0], 0, 0),
                         InterlockedCompareExchange(&g_drv.bulkOutSlotBusy[1], 0, 0));
                return false;
            }
        }

        // Revisar el USBD_STATUS del envío asíncrono anterior incluso cuando ya completó
        {
            LONG prevSt = InterlockedExchange(&g_drv.bulkOutStatus, 0);
            if (prevSt != 0) {
                SetDriverLastError(static_cast<u32>(prevSt),
                                   "Fallo Bulk OUT previo USBD_STATUS=0x%08X",
                                   static_cast<unsigned>(prevSt));
                LogError("[BT-ACL-TX] Fallo Bulk OUT previo USBD_STATUS=0x%08X (handle=0x%08X).",
                         static_cast<unsigned>(prevSt),
                         static_cast<unsigned>(g_drv.bulkOutHandle));
                return false;
            }
        }

        u32 slot = g_drv.bulkTxSlot & 1u;
        if (InterlockedCompareExchange(&g_drv.bulkOutSlotBusy[slot], 0, 0) != 0) {
            slot ^= 1u;
            if (InterlockedCompareExchange(&g_drv.bulkOutSlotBusy[slot], 0, 0) != 0) {
                LogError("[BT-ACL-TX] Ambos TRB Bulk OUT ocupados; omitiendo envio seguro.");
                return false;
            }
        }
        g_drv.bulkTxSlot = slot ^ 1u;
        memcpy(g_drv.bulkTxBuf[slot], data, len);

        UsbTrb* outTrb = GetBulkOutTrb(slot);
        outTrb->endpoint      = g_drv.bulkOutHandle;
        outTrb->buffer        = g_drv.bulkTxBuf[slot];
        outTrb->length        = len;
        outTrb->flags         = 1;
        outTrb->callback      = reinterpret_cast<u32>(OnBulkOutCompleteCb);
        outTrb->savedEndpoint = g_drv.bulkOutHandle;

        InterlockedExchange(&g_drv.bulkOutStatus, 0);
        InterlockedExchange(&g_drv.bulkOutSlotBusy[slot], 1);
        InterlockedExchange(&g_drv.bulkOutPending, 1);
        const u32 slotTag = (slot == 0u) ? BT_USBD_TAG_BULKOUT0 : BT_USBD_TAG_BULKOUT1;
        if (!PostBtUsbdCall(BT_USBD_OP_QUEUE_BT, g_drv.device, outTrb, slotTag)) {
            FailTaggedBtTransferFromDpc(slotTag, STATUS_UNSUCCESSFUL);
            return false;
        }

        if (asyncMode) {
            return true;
        }

        // Señalización L2CAP/AVDTP: esperar confirmación síncrona con QPC
        const LONGLONG waitStart = GetPerfNow();
        while (InterlockedCompareExchange(&g_drv.bulkOutSlotBusy[slot], 0, 0) != 0) {
            if (InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
                InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0) {
                return false;
            }
            LONGLONG elapsed = GetPerfNow() - waitStart;
            if (elapsed >= max600Ms) {
                break;
            }
            if (elapsed < spin6Ms) {
                Sleep(0);
            } else {
                Sleep(1);
            }
        }

        if (InterlockedCompareExchange(&g_drv.bulkOutSlotBusy[slot], 0, 0) != 0) {
            if (g_drv.p_CancelAsyncTransfer && g_drv.device) {
                PostBtUsbdCall(BT_USBD_OP_CANCEL_BT, g_drv.device, outTrb, BT_USBD_TAG_NONE);
            }
            for (DWORD cw = 0; cw < 500u && InterlockedCompareExchange(&g_drv.bulkOutSlotBusy[slot], 0, 0) != 0; cw += 10u) {
                Sleep(10);
            }
            SetDriverLastError(0xC00000B5u, "Timeout Bulk OUT USBD_STATUS=0xC00000B5 (len=%u)", static_cast<unsigned>(len));
            LogError("[BT-ACL-TX] Timeout enviando paquete Bulk OUT USBD_STATUS=0xC00000B5 (len=%u slot=%u handle=0x%08X).",
                     static_cast<unsigned>(len),
                     static_cast<unsigned>(slot),
                     static_cast<unsigned>(g_drv.bulkOutHandle));
            return false;
        }

        LONG txSt = InterlockedExchange(&g_drv.bulkOutStatus, 0);
        if (txSt != 0) {
            SetDriverLastError(static_cast<u32>(txSt),
                               "Fallo Bulk OUT USBD_STATUS=0x%08X",
                               static_cast<unsigned>(txSt));
            LogError("[BT-ACL-TX] Fallo Bulk OUT USBD_STATUS=0x%08X (len=%u handle=0x%08X).",
                     static_cast<unsigned>(txSt),
                     static_cast<unsigned>(len),
                     static_cast<unsigned>(g_drv.bulkOutHandle));
            return false;
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        u32 exc = static_cast<u32>(GetExceptionCode());
        // CRITICO: si p_QueueAsyncTransfer lanza una excepcion (p. ej. 0xC0000005
        // durante una transicion de titulo), el TRB NO quedo encolado, asi que hay
        // que liberar AMBOS slots. Antes solo se reseteaba bulkOutPending y los dos
        // bulkOutSlotBusy quedaban en 1 para siempre -> "Ambos TRB Bulk OUT ocupados"
        // y el audio A2DP dejaba de enviar por completo (no se reconectaba).
        InterlockedExchange(&g_drv.bulkOutPending, 0);
        InterlockedExchange(&g_drv.bulkOutSlotBusy[0], 0);
        InterlockedExchange(&g_drv.bulkOutSlotBusy[1], 0);
        SetDriverLastError(exc, "Excepcion en Bulk OUT: 0x%08X", static_cast<unsigned>(exc));
        LogError("[BT-ACL-TX] Excepcion en Bulk OUT: 0x%08X (slots liberados).", static_cast<unsigned>(exc));
        // El TRB nunca llego a USBD, asi que OnBulkOutCompleteCb no corre y la racha
        // de fallos no avanza. Contar aqui el fallo y, tras 3 seguidos, pedir la
        // recuperacion HCI (recoverRequested) para que el worker reinicie el
        // controlador en lugar de quedarse con el audio roto para siempre.
        if (InterlockedIncrement(&g_drv.bulkOutFailStreak) >= 3) {
            InterlockedExchange(&g_drv.bulkOutFailStreak, 0);
            InterlockedExchange(&g_drv.recoverRequested, 1);
        }
        return false;
    }
}

static void PumpAclTx() {
    if (InterlockedCompareExchange(&g_drv.bulkOutPending, 0, 0) != 0) return;
    if (!g_drv.device || g_drv.bulkOutHandle == 0 || !g_drv.p_QueueAsyncTransfer) return;

    AclTxPacket staged;
    const LONG hHid = InterlockedCompareExchange(&g_hidTxHead, 0, 0);
    const LONG tHid = g_hidTxTail;
    const LONG hAud = InterlockedCompareExchange(&g_audioTxHead, 0, 0);
    const LONG tAud = g_audioTxTail;
    __lwsync();
    if (hHid != tHid) {
        const AclTxPacket& p = g_hidTxQ[tHid & 7];
        staged.len = p.len;
        if (staged.len > 660u) staged.len = 660u;
        memcpy(staged.data, p.data, staged.len);
        __lwsync();
        InterlockedExchange(&g_hidTxTail, tHid + 1);
    } else if (hAud != tAud) {
        const AclTxPacket& p = g_audioTxQ[tAud & 7];
        staged.len = p.len;
        if (staged.len > 660u) staged.len = 660u;
        memcpy(staged.data, p.data, staged.len);
        __lwsync();
        InterlockedExchange(&g_audioTxTail, tAud + 1);
    } else {
        return;
    }
    SubmitAclPacketBulkOutInner(staged.data, staged.len, true);
}

static bool SubmitAclPacketBulkOut(const u8* data, u16 len, bool asyncMode) {
    // Encola sin bloquear; el worker bombea HID primero y audio despues.
    return EnqueueAcl(data, len, asyncMode);
}

static bool StackSendHciCmdBridge(u16 opcode, const u8* params, u8 paramLen) {
    // Con 4 dispositivos + audio el dongle tarda mas en aceptar comandos EP0.
    // 700 ms hacia que Create_Connection fallara y no se pudiera pasar del 2o.
    DWORD timeout = 700;
    if (opcode == HCI_OP_CREATE_CONNECTION ||
        opcode == HCI_OP_DISCONNECT ||
        opcode == HCI_OP_ACCEPT_CONN_REQ) {
        timeout = 1800;
    }
    return SubmitHciCommandEp0(opcode, params, paramLen, timeout);
}

static bool StackSendAclDataBridge(const u8* data, u16 len) {
    if (!data || len < 2u) return false;
    const u16 handle = static_cast<u16>(data[0] | (static_cast<u16>(data[1]) << 8)) & 0x0FFFu;
    const bool isAudio = (handle == g_drv.btStack.GetAudioAclHandle());
    return SubmitAclPacketBulkOut(data, len, isAudio);
}

static bool WaitHciCommandEvent(
    u16 expectedOpcode,
    u8* outEvt,
    u16& outEvtLen,
    bool acceptCmdStatus,
    DWORD timeoutMs
) {
    DWORD elapsed = 0;
    while (elapsed < timeoutMs) {
        if (InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
            InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0) {
            return false;
        }
        u8 evt[kHciEvtMaxBytes];
        u16 len = 0;
        int evBudget = 32;
        while (evBudget-- > 0 && PopHciEvent(evt, len, sizeof(evt))) {
            if (len >= 5 && evt[0] == HCI_EVT_COMMAND_COMPLETE) {
                u16 op = BT_READ_LE16(&evt[3]);
                if (op == expectedOpcode) {
                    memcpy(outEvt, evt, len);
                    outEvtLen = len;
                    return true;
                }
                g_drv.btStack.OnHciEvent(evt, len);
            } else if (acceptCmdStatus && len >= 6 && evt[0] == HCI_EVT_COMMAND_STATUS) {
                u16 op = BT_READ_LE16(&evt[4]);
                if (op == expectedOpcode) {
                    memcpy(outEvt, evt, len);
                    outEvtLen = len;
                    return true;
                }
                g_drv.btStack.OnHciEvent(evt, len);
            } else {
                // No perder eventos ACL/SSP mientras se espera un Command Complete/Status
                g_drv.btStack.OnHciEvent(evt, len);
            }
        }
        Sleep(10);
        elapsed += 10;
    }
    return false;
}

static bool SendHciCommandAndWaitComplete(
    u16 opcode,
    const u8* params,
    u8 paramLen,
    u8* outEvt,
    u16& outEvtLen,
    DWORD timeoutMs
) {
    if (!SubmitHciCommandEp0(opcode, params, paramLen, 800)) {
        return false;
    }
    return WaitHciCommandEvent(opcode, outEvt, outEvtLen, false, timeoutMs);
}

// Puente sincrono para BLE/SMP (HCI_LE_Encrypt, HCI_LE_Rand, etc.).
static bool BleStackSendHciCmdWait(
    u16 opcode,
    const u8* params,
    u8 paramLen,
    u8* outEvt,
    u16 outCap,
    u16* outLen,
    unsigned int timeoutMs
) {
    if (!outEvt || outCap == 0u || !outLen) return false;
    u8 evt[kHciEvtMaxBytes];
    u16 evtLen = 0;
    if (!SendHciCommandAndWaitComplete(opcode, params, paramLen, evt, evtLen, timeoutMs)) {
        return false;
    }
    if (evtLen > outCap) evtLen = outCap;
    memcpy(outEvt, evt, evtLen);
    *outLen = evtLen;
    return true;
}

static bool SendHciCommandAndWaitStatus(
    u16 opcode,
    const u8* params,
    u8 paramLen,
    u8* outStatus,
    DWORD timeoutMs
) {
    if (!SubmitHciCommandEp0(opcode, params, paramLen, 800)) {
        return false;
    }
    u8 evt[kHciEvtMaxBytes];
    u16 evtLen = 0;
    if (!WaitHciCommandEvent(opcode, evt, evtLen, true, timeoutMs)) {
        return false;
    }
    if (evt[0] == HCI_EVT_COMMAND_STATUS && evtLen >= 3) {
        *outStatus = evt[2];
        return true;
    }
    if (evt[0] == HCI_EVT_COMMAND_COMPLETE && evtLen >= 6) {
        *outStatus = evt[5];
        return true;
    }
    return false;
}

static inline u32 BtReadLe32(const u8* p) {
    return static_cast<u32>(p[0]) |
           (static_cast<u32>(p[1]) << 8) |
           (static_cast<u32>(p[2]) << 16) |
           (static_cast<u32>(p[3]) << 24);
}

static const char* ResolveRealtekFirmwareByVersion(u16 lmpSub, u16 hciRev) {
    switch (lmpSub) {
        case 0x8761u:
            if (hciRev == 0x000Au) return "rtl8761a_fw.bin";
            if (hciRev == 0x000Cu) return "rtl8761cu_fw.bin";
            return "rtl8761bu_fw.bin";
        case 0x1200u:
            return "rtl8723a_fw.bin";
        case 0x8723u:
            return (hciRev == 0x000Du) ? "rtl8723d_fw.bin" : "rtl8723b_fw.bin";
        case 0x8821u:
            return (hciRev == 0x000Au) ? "rtl8821a_fw.bin" : "rtl8821c_fw.bin";
        case 0x8822u:
            return (hciRev == 0x000Bu) ? "rtl8822b_fw.bin" : "rtl8822cu_fw.bin";
        case 0x8851u:
            return "rtl8851bu_fw.bin";
        case 0x8852u:
            if (hciRev == 0x000Au) return "rtl8852au_fw.bin";
            if (hciRev == 0x000Bu) return "rtl8852bu_fw.bin";
            return "rtl8852cu_fw.bin";
        case 0x8922u:
            return "rtl8922au_fw.bin";
        default:
            return NULL;
    }
}

// Carga de firmware externo (Realtek RTL8761B/BU, Broadcom BCM20702, etc.)
// En Realtek se envian fragmentos HCI 0xFC20 de hasta 252 bytes con indice de
// 7 bits (flag 0x80 en el ultimo). Soporta contenedores EPATCH v1 ("Realtech")
// seleccionando el bloque segun ROM_VERSION + 1 y sustituyendo los 4 bytes
// finales con fw_version antes de concatenar *_config.bin.
// Rutas donde puede vivir firmware\*.bin. No se asume una sola unidad: en
// algunas consolas Hdd1: no esta montado al arrancar (o el plugin se lanza
// desde Usb0:/ABadAvatar) y el firmware existe en otra raiz.
static const char* const kFirmwareRoots[] = {
    "Hdd1:\\Apps\\AnyLink 360",
    "Hdd:\\Apps\\AnyLink 360",
    "Usb0:\\Apps\\AnyLink 360",
    "Usb1:\\Apps\\AnyLink 360",
    "Usb2:\\Apps\\AnyLink 360",
    "Usb:\\Apps\\AnyLink 360"
};

static bool FindFirmwarePath(const char* name, char* outPath, size_t outSize,
                             char* outRoot, size_t rootSize) {
    if (!name || name[0] == '\0' || !outPath || outSize == 0u) return false;
    for (int i = -1; i < static_cast<int>(sizeof(kFirmwareRoots) / sizeof(kFirmwareRoots[0])); ++i) {
        const char* root = (i < 0)
            ? ((g_drv.appsDir[0] != '\0') ? g_drv.appsDir : NULL)
            : kFirmwareRoots[i];
        if (!root || root[0] == '\0') continue;
        _snprintf(outPath, outSize, "%s\\firmware\\%s", root, name);
        outPath[outSize - 1u] = '\0';
        FILE* probe = fopen(outPath, "rb");
        if (probe) {
            fclose(probe);
            if (outRoot && rootSize > 0u) {
                _snprintf(outRoot, rootSize, "%s", root);
                outRoot[rootSize - 1u] = '\0';
            }
            return true;
        }
    }
    return false;
}

static bool TryLoadFirmware(const char* fwFilename, bool isBroadcom, const char* fallbackConfigName = NULL) {
    if (!fwFilename || fwFilename[0] == '\0') {
        LogError("[BT-FW] Firmware requerido pero sin nombre; omitido.");
        return false;
    }
    char baseAppsDir[260];
    char path[260];
    if (!FindFirmwarePath(fwFilename, path, sizeof(path), baseAppsDir, sizeof(baseAppsDir))) {
        _snprintf(path, sizeof(path), "%s\\firmware\\%s",
                  (g_drv.appsDir[0] != '\0') ? g_drv.appsDir : "Hdd1:\\Apps\\AnyLink 360",
                  fwFilename);
        path[sizeof(path) - 1] = '\0';
        LogError("[BT-FW] Firmware no encontrado en Hdd1:/Hdd:/Usb0-2: (%s); "
                 "el dongle no escaneara hasta subirlo a Apps\\AnyLink 360\\firmware.",
                 fwFilename);
        ShowConsoleNotification(LT(LT_BT_FIRMWARE_MISSING));
        return false;
    }
    FILE* f = fopen(path, "rb");
    if (!f) {
        LogError("[BT-FW] Firmware no se pudo abrir: %s.", path);
        ShowConsoleNotification(LT(LT_BT_FIRMWARE_MISSING));
        return false;
    }

    u8 evt[kHciEvtMaxBytes]; u16 evtLen = 0;
    bool ok = true;

    if (isBroadcom) {
        // .hcd Broadcom: secuencia de comandos HCI (opcode LE + len + params).
        LogInfo("[BT-FW] Cargando %s (Broadcom .hcd)...", fwFilename);
        if (!SendHciCommandAndWaitComplete(0xFC2Eu, NULL, 0, evt, evtLen, 1500)) {
            LogInfo("[BT-FW] Aviso: 0xFC2E sin respuesta (continuando con .hcd)...");
        } else {
            Sleep(50);
        }
        u8 bcmHdr[3];
        while (fread(bcmHdr, 1, 3, f) == 3) {
            const u16 op = static_cast<u16>(bcmHdr[0]) | (static_cast<u16>(bcmHdr[1]) << 8);
            const u8 plen = bcmHdr[2];
            u8 params[255];
            if (plen > 0u && fread(params, 1, plen, f) != plen) { ok = false; break; }
            if (!SendHciCommandAndWaitComplete(op, plen > 0u ? params : NULL, plen, evt, evtLen, 1500)) {
                LogError("[BT-FW] Fallo en comando 0x%04X del .hcd.", static_cast<unsigned>(op));
                ok = false;
                break;
            }
        }
    } else {
        fseek(f, 0, SEEK_END);
        const long fwSize = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (fwSize <= 0) {
            ok = false;
        } else {
            u8 cfg[256];
            size_t cfgLen = 0u;
            char cfgName[64] = "";
            const char* fwDot = strstr(fwFilename, "_fw.");
            if (fwDot) {
                const size_t prefix = static_cast<size_t>(fwDot - fwFilename);
                _snprintf(cfgName, sizeof(cfgName), "%.*s_config.bin", static_cast<int>(prefix), fwFilename);
                cfgName[sizeof(cfgName) - 1] = '\0';
                char cfgPath[260];
                _snprintf(cfgPath, sizeof(cfgPath), "%s\\firmware\\%s", baseAppsDir, cfgName);
                cfgPath[sizeof(cfgPath) - 1] = '\0';
                FILE* cf = fopen(cfgPath, "rb");
                if (cf) { cfgLen = fread(cfg, 1, sizeof(cfg), cf); fclose(cf); }
            }
            if (cfgLen == 0u && fallbackConfigName && fallbackConfigName[0] != '\0') {
                _snprintf(cfgName, sizeof(cfgName), "%s", fallbackConfigName);
                cfgName[sizeof(cfgName) - 1] = '\0';
                char cfgPath[260];
                _snprintf(cfgPath, sizeof(cfgPath), "%s\\firmware\\%s", baseAppsDir, cfgName);
                cfgPath[sizeof(cfgPath) - 1] = '\0';
                FILE* cf = fopen(cfgPath, "rb");
                if (cf) {
                    cfgLen = fread(cfg, 1, sizeof(cfg), cf);
                    fclose(cf);
                    LogInfo("[BT-FW] Usando config de respaldo %s (%u B) para %s.",
                            cfgName, static_cast<unsigned>(cfgLen), fwFilename);
                }
            }

            u8 hdr[14];
            memset(hdr, 0, sizeof(hdr));
            const size_t hdrGot = fread(hdr, 1, sizeof(hdr), f);

            if (fwSize >= 8 && hdrGot >= 8 && memcmp(hdr, "RTBTCore", 8) == 0) {
                LogInfo("[BT-FW] Contenedor RTBTCore v2 (%s) no soportado aun; continuando con ROM.",
                        fwFilename);
                fclose(f);
                return false;
            } else if (fwSize >= 14 && hdrGot == 14 && memcmp(hdr, "Realtech", 8) == 0) {
                u8 romVer = 1u;
                if (SendHciCommandAndWaitComplete(HCI_OP_RTL_READ_ROM_VER, NULL, 0, evt, evtLen, 1200) &&
                    evtLen >= 7u && evt[5] == 0x00u) {
                    romVer = evt[6];
                }
                const u16 targetChipId = static_cast<u16>(romVer + 1u);
                const u16 numPatches = BT_READ_LE16(&hdr[12]);
                if (numPatches == 0u || numPatches > 32u) {
                    LogError("[BT-FW] EPATCH numPatches invalido (%u) en %s.",
                             static_cast<unsigned>(numPatches), fwFilename);
                    ok = false;
                } else {
                    u8 tbl[32 * 8];
                    const size_t tblBytes = static_cast<size_t>(numPatches) * 8u;
                    if (fread(tbl, 1, tblBytes, f) != tblBytes) {
                        ok = false;
                    } else {
                        int chosen = static_cast<int>(numPatches) - 1;
                        for (int p = 0; p < static_cast<int>(numPatches); ++p) {
                            const u16 cid = BT_READ_LE16(&tbl[p * 2]);
                            if (cid == targetChipId) {
                                chosen = p;
                                break;
                            }
                        }
                        const u32 patchLen = BT_READ_LE16(&tbl[numPatches * 2 + chosen * 2]);
                        const u32 patchOff = BtReadLe32(&tbl[numPatches * 4 + chosen * 4]);
                        if (patchLen < 4u || patchOff >= static_cast<u32>(fwSize) ||
                            patchLen > static_cast<u32>(fwSize) - patchOff) {
                            LogError("[BT-FW] Bloque EPATCH invalido off=%u len=%u en %s.",
                                     static_cast<unsigned>(patchOff), static_cast<unsigned>(patchLen), fwFilename);
                            ok = false;
                        } else {
                            const u32 totalPayload = patchLen + static_cast<u32>(cfgLen);
                            const u32 totalFrags = (totalPayload + 251u) / 252u;
                            u16 idx = 0u;
                            u8 chunk[252];
                            LogInfo("[BT-FW] EPATCH %s (rom=%u id=%u off=%u len=%u) + %s (%u B) -> %u frags...",
                                    fwFilename, static_cast<unsigned>(romVer), static_cast<unsigned>(targetChipId),
                                    static_cast<unsigned>(patchOff), static_cast<unsigned>(patchLen),
                                    cfgLen ? cfgName : "(sin config)", static_cast<unsigned>(cfgLen),
                                    static_cast<unsigned>(totalFrags));
                            for (u32 pos = 0u; pos < totalPayload && ok; ) {
                                const size_t n = (totalPayload - pos >= 252u)
                                    ? 252u
                                    : static_cast<size_t>(totalPayload - pos);
                                for (size_t k = 0u; k < n; ) {
                                    const u32 cur = pos + static_cast<u32>(k);
                                    if (cur < patchLen - 4u) {
                                        const size_t avail = static_cast<size_t>((patchLen - 4u) - cur);
                                        const size_t take = (avail < (n - k)) ? avail : (n - k);
                                        fseek(f, static_cast<long>(patchOff + cur), SEEK_SET);
                                        if (fread(chunk + k, 1, take, f) != take) {
                                            ok = false;
                                            break;
                                        }
                                        k += take;
                                    } else if (cur < patchLen) {
                                        const size_t vOff = static_cast<size_t>(cur - (patchLen - 4u));
                                        chunk[k++] = hdr[8u + vOff];
                                    } else {
                                        const size_t cOff = static_cast<size_t>(cur - patchLen);
                                        const size_t avail = cfgLen - cOff;
                                        const size_t take = (avail < (n - k)) ? avail : (n - k);
                                        memcpy(chunk + k, cfg + cOff, take);
                                        k += take;
                                    }
                                }
                                if (!ok) break;
                                u8 params[253];
                                u8 indexByte = static_cast<u8>(idx & 0x7Fu);
                                if (pos + static_cast<u32>(n) >= totalPayload) indexByte |= 0x80u;
                                params[0] = indexByte;
                                memcpy(params + 1, chunk, n);
                                if (!SendHciCommandAndWaitComplete(0xFC20u, params, static_cast<u8>(n + 1u), evt, evtLen, 3000)) {
                                    LogError("[BT-FW] Fallo en fragmento EPATCH idx=%u.", static_cast<unsigned>(idx));
                                    ok = false;
                                    break;
                                }
                                ++idx;
                                if (idx == 0x7Fu) idx = 1u;
                                pos += static_cast<u32>(n);
                            }
                        }
                    }
                }
            } else {
                const long total = fwSize + static_cast<long>(cfgLen);
                const long totalFrags = (total + 251L) / 252L;
                u16 idx = 0u;
                u8 chunk[252];
                LogInfo("[BT-FW] Cargando %s (%ld bytes) + %s (%u bytes) via 0xFC20, %ld fragmentos...",
                        fwFilename, fwSize,
                        cfgLen ? cfgName : "(sin config)", static_cast<unsigned>(cfgLen), totalFrags);
                for (long i = 0; i < totalFrags; ++i) {
                    const long off = i * 252L;
                    size_t n = 0u;
                    if (off < fwSize) {
                        fseek(f, off, SEEK_SET);
                        const size_t want = static_cast<size_t>((fwSize - off) >= 252L ? 252L : (fwSize - off));
                        n = fread(chunk, 1, want, f);
                        if (n < 252u && cfgLen > 0u) {
                            const size_t room = 252u - n;
                            const size_t take = (cfgLen < room) ? cfgLen : room;
                            memcpy(chunk + n, cfg, take);
                            n += take;
                        }
                    } else if (cfgLen > 0u) {
                        const size_t cfgOff = static_cast<size_t>(off - fwSize);
                        if (cfgOff < cfgLen) {
                            const size_t take = (cfgLen - cfgOff) >= 252u ? 252u : (cfgLen - cfgOff);
                            memcpy(chunk, cfg + cfgOff, take);
                            n = take;
                        }
                    }
                    if (n == 0u) break;
                    u8 params[253];
                    u8 indexByte = static_cast<u8>(idx & 0x7Fu);
                    if (i == totalFrags - 1) indexByte |= 0x80u;
                    params[0] = indexByte;
                    memcpy(params + 1, chunk, n);
                    if (!SendHciCommandAndWaitComplete(0xFC20u, params, static_cast<u8>(n + 1), evt, evtLen, 3000)) {
                        LogError("[BT-FW] Fallo en el fragmento %u.", static_cast<unsigned>(i));
                        ok = false;
                        break;
                    }
                    ++idx;
                    if (idx == 0x7Fu) idx = 1u;
                }
            }
        }
    }
    fclose(f);

    if (ok) LogInfo("[BT-FW] Firmware enviado correctamente.");
    return ok;
}

static bool RunHciInitializationSequence() {
    // Los clones CSR 4.0 Mini (0A12:0001) suelen tardar más en responder tras el
    // attach USB; darles margen extra evita el "BT adapter not ready" (issue #31).
    const bool isCsrClone = (g_drv.adapterInfo.profile.quirks & BT_QUIRK_CSR_FAKE_CLONE) != 0;
    Sleep(isCsrClone ? 900 : 450);
    FlushHciEvents();

    u8 evt[kHciEvtMaxBytes];
    u16 evtLen = 0;

    // a) HCI_Reset (0x0C03) con espera Realtek, diagnostico y recuperacion de DATA toggle en EP Interrupt
    bool resetOk = false;
    bool lastEp0Ok = false;
    for (int attempt = 0; attempt < 5 && !resetOk; ++attempt) {
        lastEp0Ok = SubmitHciCommandEp0(HCI_OP_RESET_CTRL, NULL, 0, 2000);
        if (lastEp0Ok && WaitHciCommandEvent(HCI_OP_RESET_CTRL, evt, evtLen, false, 1200)) {
            if (evtLen >= 6 && evt[5] == 0x00u) {
                resetOk = true;
                break;
            }
        }
        if (attempt == 0) {
            LogInfo("[BT] HCI_Reset intento 1 sin respuesta (ep0=%d ctrlSt=0x%08X intrArmed=%ld evt=%ld/%ld); "
                    "aplicando CLEAR_FEATURE(HALT) en EP 0x%02X...",
                    lastEp0Ok ? 1 : 0,
                    static_cast<unsigned>(InterlockedCompareExchange(&g_drv.ctrlStatus, 0, 0)),
                    InterlockedCompareExchange(&g_drv.intrArmed, 0, 0),
                    InterlockedCompareExchange(&g_drv.evtCons, 0, 0),
                    InterlockedCompareExchange(&g_drv.evtProd, 0, 0),
                    static_cast<unsigned>(g_drv.adapterInfo.intrInAddr));
            SubmitClearEndpointHalt(g_drv.adapterInfo.intrInAddr);
            if (InterlockedCompareExchange(&g_drv.intrArmed, 0, 0) == 0) {
                RequestArmInterruptInFromWorker();
            }
        } else if (attempt == 2) {
            if (SendHciCommandAndWaitComplete(HCI_OP_READ_LOCAL_VER, NULL, 0, evt, evtLen, 1000) &&
                evtLen >= 14 && evt[5] == 0x00u) {
                LogInfo("[BT] Controlador respondio a Read_Local_Version tras HCI_Reset silencioso; continuando.");
                resetOk = true;
                break;
            }
        }
        Sleep(200);
    }
    if (!resetOk) {
        LogError("[BT] HCI_Reset (0x0C03) sin respuesta (ep0=%d ctrlSt=0x%08X intrArmed=%ld).",
                 lastEp0Ok ? 1 : 0,
                 static_cast<unsigned>(InterlockedCompareExchange(&g_drv.ctrlStatus, 0, 0)),
                 InterlockedCompareExchange(&g_drv.intrArmed, 0, 0));
        return false;
    }
    LogInfo("[BT] HCI_Reset (0x0C03) OK.");

    // b) HCI_Read_Local_Version_Information (0x1001) antes de cargar firmware para
    // detectar fabricante/subversion (ej. Realtek no listado por VID/PID).
    u8 hciVer = 0u;
    u16 hciRev = 0u, mfgId = 0u, lmpSub = 0u;
    bool gotVer = false;
    if (SendHciCommandAndWaitComplete(HCI_OP_READ_LOCAL_VER, NULL, 0, evt, evtLen, 1200) &&
        evtLen >= 14 && evt[5] == 0x00u) {
        hciVer         = evt[6];
        hciRev         = BT_READ_LE16(&evt[7]);
        u8 lmpVer      = evt[9];
        mfgId          = BT_READ_LE16(&evt[10]);
        lmpSub         = BT_READ_LE16(&evt[12]);
        gotVer         = true;

        EnterCriticalSection(&g_drv.lock);
        g_drv.adapterInfo.hciVersion     = hciVer;
        g_drv.adapterInfo.hciRevision    = hciRev;
        g_drv.adapterInfo.lmpVersion     = lmpVer;
        g_drv.adapterInfo.manufacturerId = mfgId;
        g_drv.adapterInfo.lmpSubversion  = lmpSub;
        _snprintf(g_drv.adapterInfo.hciVersionStr, sizeof(g_drv.adapterInfo.hciVersionStr),
                  "%s", HciVersionToString(hciVer));
        g_drv.adapterInfo.hciVersionStr[sizeof(g_drv.adapterInfo.hciVersionStr) - 1] = '\0';
        LeaveCriticalSection(&g_drv.lock);

        LogInfo("[BT] HCI Version: %s (0x%02X rev 0x%04X) | Manufacturer: 0x%04X lmpSub=0x%04X",
                HciVersionToString(hciVer),
                static_cast<unsigned>(hciVer),
                static_cast<unsigned>(hciRev),
                static_cast<unsigned>(mfgId),
                static_cast<unsigned>(lmpSub));
    } else {
        LogError("[BT] HCI_Read_Local_Version_Information (0x1001) fallo.");
    }

    // Carga de firmware externo (prioriza bt_<vid>_<pid>.* personalizado, luego perfil o Realtek LocalVersion).
    const char* fwToLoad = NULL;
    bool fwBroadcom = false;
    char customFwName[64] = "";
    u16 adVid = 0u, adPid = 0u;
    EnterCriticalSection(&g_drv.lock);
    adVid = g_drv.adapterInfo.vendorId;
    adPid = g_drv.adapterInfo.productId;
    LeaveCriticalSection(&g_drv.lock);
    if (adVid != 0u || adPid != 0u) {
        char customPath[260];
        _snprintf(customFwName, sizeof(customFwName), "bt_%04x_%04x.hcd",
                  static_cast<unsigned>(adVid), static_cast<unsigned>(adPid));
        customFwName[sizeof(customFwName) - 1] = '\0';
        if (FindFirmwarePath(customFwName, customPath, sizeof(customPath), NULL, 0)) {
            fwToLoad = customFwName;
            fwBroadcom = true;
            LogInfo("[BT-FW] Usando firmware personalizado por VID:PID: %s", customFwName);
        } else {
            _snprintf(customFwName, sizeof(customFwName), "bt_%04x_%04x_fw.bin",
                      static_cast<unsigned>(adVid), static_cast<unsigned>(adPid));
            customFwName[sizeof(customFwName) - 1] = '\0';
            if (FindFirmwarePath(customFwName, customPath, sizeof(customPath), NULL, 0)) {
                fwToLoad = customFwName;
                fwBroadcom = false;
                LogInfo("[BT-FW] Usando firmware personalizado por VID:PID: %s", customFwName);
            }
        }
    }

    const BtAdapterProfile& prof = g_drv.adapterInfo.profile;
    const char* rtlByVerFw = (gotVer && mfgId == 0x005Du)
        ? ResolveRealtekFirmwareByVersion(lmpSub, hciRev)
        : NULL;
    char fallbackCfgName[64] = "";
    if (!fwBroadcom) {
        const char* cfgSrcFw = NULL;
        if (prof.firmwareFilename && prof.firmwareFilename[0] != '\0' && prof.family == CHIPSET_REALTEK) {
            cfgSrcFw = prof.firmwareFilename;
        } else if (rtlByVerFw) {
            cfgSrcFw = rtlByVerFw;
        }
        if (cfgSrcFw) {
            const char* dot = strstr(cfgSrcFw, "_fw.");
            if (dot) {
                _snprintf(fallbackCfgName, sizeof(fallbackCfgName), "%.*s_config.bin",
                          static_cast<int>(dot - cfgSrcFw), cfgSrcFw);
                fallbackCfgName[sizeof(fallbackCfgName) - 1] = '\0';
            }
        }
    }
    if (fwToLoad == NULL) {
        if ((prof.quirks & BT_QUIRK_NEEDS_FIRMWARE_UPLOAD) != 0 &&
            prof.firmwareFilename && prof.firmwareFilename[0] != '\0') {
            fwToLoad = prof.firmwareFilename;
            fwBroadcom = (prof.family == CHIPSET_BROADCOM);
        } else if (rtlByVerFw) {
            fwToLoad = rtlByVerFw;
            LogInfo("[BT-FW] Realtek detectado por LocalVersion (lmpSub=0x%04X hciRev=0x%04X) -> %s",
                    static_cast<unsigned>(lmpSub), static_cast<unsigned>(hciRev), fwToLoad);
        }
    }

    const bool fwRequired = ((prof.quirks & BT_QUIRK_NEEDS_FIRMWARE_UPLOAD) != 0) &&
                            prof.firmwareFilename && prof.firmwareFilename[0] != '\0';
    if (fwToLoad != NULL &&
        TryLoadFirmware(fwToLoad, fwBroadcom,
                        (!fwBroadcom && fallbackCfgName[0] != '\0') ? fallbackCfgName : NULL)) {
        SendHciCommandAndWaitComplete(HCI_OP_RESET_CTRL, NULL, 0, evt, evtLen, 1500);
        Sleep(150);
        if (SendHciCommandAndWaitComplete(HCI_OP_READ_LOCAL_VER, NULL, 0, evt, evtLen, 1200) &&
            evtLen >= 14 && evt[5] == 0x00u) {
            hciVer    = evt[6];
            hciRev    = BT_READ_LE16(&evt[7]);
            u8 lmpVer = evt[9];
            mfgId     = BT_READ_LE16(&evt[10]);
            lmpSub    = BT_READ_LE16(&evt[12]);

            EnterCriticalSection(&g_drv.lock);
            g_drv.adapterInfo.hciVersion     = hciVer;
            g_drv.adapterInfo.hciRevision    = hciRev;
            g_drv.adapterInfo.lmpVersion     = lmpVer;
            g_drv.adapterInfo.manufacturerId = mfgId;
            g_drv.adapterInfo.lmpSubversion  = lmpSub;
            _snprintf(g_drv.adapterInfo.hciVersionStr, sizeof(g_drv.adapterInfo.hciVersionStr),
                      "%s", HciVersionToString(hciVer));
            g_drv.adapterInfo.hciVersionStr[sizeof(g_drv.adapterInfo.hciVersionStr) - 1] = '\0';
            LeaveCriticalSection(&g_drv.lock);

            LogInfo("[BT] Post-FW Local Version: hci=0x%02X rev=0x%04X lmpSub=0x%04X",
                    static_cast<unsigned>(hciVer),
                    static_cast<unsigned>(hciRev),
                    static_cast<unsigned>(lmpSub));
        }
    } else if (fwToLoad != NULL && fwRequired) {
        // Este controlador (Realtek/Broadcom) no funciona sin su firmware: no
        // marcar el adaptador como listo ni continuar con una pila a medias.
        // El bucle de inicializacion reintenta y, si el usuario copia el .bin
        // mas tarde, la siguiente pasada lo carga.
        EnterCriticalSection(&g_drv.lock);
        g_drv.adapterInfo.hciReady = false;
        LeaveCriticalSection(&g_drv.lock);
        InterlockedExchange(&g_drv.adapterChangedForUi, 1);
        LogError("[BT-FW] Firmware obligatorio no cargado (%s); adaptador no listo.", fwToLoad);
        return false;
    }

    // c) HCI_Read_BD_ADDR (0x1009)
    if (SendHciCommandAndWaitComplete(HCI_OP_READ_BD_ADDR_CTRL, NULL, 0, evt, evtLen, 1200) &&
        evtLen >= 12 && evt[5] == 0x00u) {
        char macStr[18];
        FormatBtMac(&evt[6], macStr);

        EnterCriticalSection(&g_drv.lock);
        memcpy(g_drv.adapterInfo.bdAddr, &evt[6], 6);
        g_drv.btStack.SetLocalBdAddr(g_drv.adapterInfo.bdAddr);
        _snprintf(g_drv.adapterInfo.macStr, sizeof(g_drv.adapterInfo.macStr), "%s", macStr);
        g_drv.adapterInfo.macStr[17] = '\0';
        LeaveCriticalSection(&g_drv.lock);

        LogInfo("[BT] MAC del adaptador: %s", macStr);
    } else {
        LogError("[BT] HCI_Read_BD_ADDR (0x1009) fallo.");
    }

    // d1) HCI_Set_Event_Mask (0x0C01) - 8 bytes explícitos solicitados para CSR8510
    static const u8 kFullEventMask[8]  = { 0xFFu, 0xFFu, 0xFBu, 0xFFu, 0x07u, 0xF8u, 0xBFu, 0x3Du };
    static const u8 kBasicEventMask[8] = { 0xFFu, 0xFFu, 0xFBu, 0xFFu, 0x07u, 0xF8u, 0x00u, 0x00u };
    bool maskOk = false;
    if (SendHciCommandAndWaitComplete(HCI_OP_SET_EVENT_MASK, kFullEventMask, 8, evt, evtLen, 1200) &&
        evtLen >= 6 && evt[5] == 0x00u) {
        maskOk = true;
    } else if (SendHciCommandAndWaitComplete(HCI_OP_SET_EVENT_MASK, kBasicEventMask, 8, evt, evtLen, 1200) &&
               evtLen >= 6 && evt[5] == 0x00u) {
        maskOk = true;
    }
    LogInfo("[BT] HCI_Set_Event_Mask (0x0C01): %s.", maskOk ? "OK" : "fallback por defecto");

    // d2) HCI_Set_Event_Filter (0x0C05) = { 0x00 } (limpiar todos los filtros)
    u8 filterClear = 0x00u;
    bool filterOk = false;
    if (SendHciCommandAndWaitComplete(HCI_OP_SET_EVENT_FILTER, &filterClear, 1, evt, evtLen, 1200) &&
        evtLen >= 6 && evt[5] == 0x00u) {
        filterOk = true;
    }
    LogInfo("[BT] HCI_Set_Event_Filter (0x0C05, 0x00): %s.", filterOk ? "OK" : "omitido");

    // d3) HCI_Write_Inquiry_Mode (0x0C45) = 0x00 (modo estándar compatible con CSR8510 A10 rev 0x3120)
    u8 inqMode = 0x00u;
    bool inqModeOk = false;
    if (SendHciCommandAndWaitComplete(HCI_OP_WRITE_INQUIRY_MODE, &inqMode, 1, evt, evtLen, 1200) &&
        evtLen >= 6 && evt[5] == 0x00u) {
        inqModeOk = true;
    }
    LogInfo("[BT] HCI_Write_Inquiry_Mode (0x0C45, modo=0x%02X): %s.",
            static_cast<unsigned>(inqMode),
            inqModeOk ? "OK" : "omitido (estandar por defecto)");

    // d4) HCI_Write_Simple_Pairing_Mode (0x0C56) = 0x01 (base Fase 2.3 Just-Works)
    u8 sspMode = 0x01u;
    bool sspOk = (SendHciCommandAndWaitComplete(HCI_OP_WRITE_SSP_MODE, &sspMode, 1, evt, evtLen, 1000) &&
                  evtLen >= 6 && evt[5] == 0x00u);
    LogInfo("[BT] HCI_Write_Simple_Pairing_Mode (0x0C56): %s.", sspOk ? "OK" : "PIN legacy");

    // d5) HCI_Read_Buffer_Size (0x1005) -> MTU ACL y créditos del controlador USB
    u16 ctrlAclLen = 256u;
    u16 ctrlAclNum = 6u;
    if (SendHciCommandAndWaitComplete(HCI_OP_READ_BUFFER_SIZE, NULL, 0, evt, evtLen, 1000) &&
        evtLen >= 13 && evt[5] == 0x00u) {
        u16 reportedLen = BT_READ_LE16(&evt[6]);
        u16 reportedNum = BT_READ_LE16(&evt[9]);
        if (reportedLen >= 64u) ctrlAclLen = reportedLen;
        if (reportedNum >= 2u)  ctrlAclNum = reportedNum;
        LogInfo("[BT] HCI Buffer Size: ACL=%uB x %u pkts",
                static_cast<unsigned>(ctrlAclLen), static_cast<unsigned>(ctrlAclNum));
    }
    // Soporte para clones CSR 4.0 / Barrot (issue #31). El "adapter not ready" de
    // esos clones se debia al HCI_Reset sin respuesta (se corrige con el warmup
    // de 900 ms), NO al tamano de los paquetes ACL. Limitar el ACL a 320 B hacia
    // que el A2DP usara FPP=3 (paquetes cada 8 ms) que en la 360 no se sostiene
    // con la granularidad de Sleep (~14-17 ms): el audio se entrecortaba y sonaba
    // mal en el CSR generico, mientras que el UB500 (640 B, FPP=7) iba perfecto.
    // Se respeta el tamano ACL que anuncia el controlador (640 B) y solo se
    // acota un numero absurdo de buffers.
    if ((g_drv.adapterInfo.profile.quirks & BT_QUIRK_FIXUP_BUFFER_SIZE) != 0) {
        if (ctrlAclLen > 640u) ctrlAclLen = 640u;
        if (ctrlAclNum > 8u)   ctrlAclNum = 8u;
        LogInfo("[BT] BT_QUIRK_FIXUP_BUFFER_SIZE: ACL acotado a %uB x %u pkts (clone CSR/Barrot; se conserva el tamano util).",
                static_cast<unsigned>(ctrlAclLen), static_cast<unsigned>(ctrlAclNum));
    }

    // d6) Nombre local, Class of Device (Audio Source), Link Policy (solo Role Switch, sin Sniff/Hold/Park) y Page Scan
    u8 localName[248];
    memset(localName, 0, sizeof(localName));
    memcpy(localName, "AnyLink 360", 11);
    SendHciCommandAndWaitComplete(HCI_OP_WRITE_LOCAL_NAME, localName, 248, evt, evtLen, 1000);

    static const u8 kAudioSrcCod[3] = { 0x04u, 0x01u, 0x08u };
    SendHciCommandAndWaitComplete(HCI_OP_WRITE_CLASS_OF_DEVICE, kAudioSrcCod, 3, evt, evtLen, 800);

    static const u8 kLinkPolicy[2] = { 0x01u, 0x00u };
    SendHciCommandAndWaitComplete(HCI_OP_WRITE_DEFAULT_LINK_POLICY, kLinkPolicy, 2, evt, evtLen, 800);

    // Page Timeout 5.12 s (0x2000 * 0.625 ms), igual que BT360. Con el valor
    // corto por defecto, el 3er/4o dispositivo fallaba con Page Timeout 0x04.
    static const u8 kPageTimeout[2] = { 0x00u, 0x20u };
    SendHciCommandAndWaitComplete(0x0C18u, kPageTimeout, 2, evt, evtLen, 800);

    u8 scanEn = 0x02u; // Page Scan habilitado
    SendHciCommandAndWaitComplete(HCI_OP_WRITE_SCAN_ENABLE, &scanEn, 1, evt, evtLen, 800);

    BtStackTransport transport;
    transport.sendHciCmd  = StackSendHciCmdBridge;
    transport.sendAclData = StackSendAclDataBridge;
    transport.sendHciCmdWait = BleStackSendHciCmdWait;
    g_drv.btStack.Reset();
    g_drv.btStack.ResetHidState();
    BtHid_Reset();
    g_drv.btStack.SetControllerBufferLimits(ctrlAclLen, ctrlAclNum);
    // BLE se activa solo cuando el HCI ya paso Reset y la carga de firmware.
    // Antes se activaba en Initialize(); cualquier comando/scan BLE que
    // llegara demasiado pronto podia interferir con el primer HCI_Reset de
    // algunos dongles en arranque en frio.
    g_drv.btStack.SetBleEnabled(g_preInitBleEnabled);
    // BLE: no deshabilitarlo por VID/PID ni por "clon CSR". Se pregunta al
    // controlador si anuncia LE y si tiene buffers utilizables. Asi los CSR
    // que no lo soportan se desactivan solos, y adaptadores como el UB4A que
    // si lo soportan conservan BLE (que sigue siendo opt-in en la config).
    bool leSupported = false;
    if (g_drv.btStack.IsBleEnabled() &&
        g_drv.adapterInfo.hciVersion >= 0x06u &&
        SendHciCommandAndWaitComplete(0x1003u, NULL, 0, evt, evtLen, 1000) &&
        evtLen >= 14u && evt[5] == 0x00u && (evt[10] & 0x40u) != 0u) {
        if (SendHciCommandAndWaitComplete(0x2002u, NULL, 0, evt, evtLen, 1000) &&
            evtLen >= 9u && evt[5] == 0x00u) {
            const u16 leMtu = BT_READ_LE16(&evt[6]);
            const u8 leNum = evt[8];
            leSupported = (leMtu >= 27u && leNum != 0u);
            if (!leSupported) {
                LogInfo("[BLE] El adaptador anuncia LE pero sin buffers utilizables (%u B x %u).",
                        static_cast<unsigned>(leMtu), static_cast<unsigned>(leNum));
            }
        } else {
            LogInfo("[BLE] Sin respuesta a LE_Read_Buffer_Size; BLE no disponible.");
        }
    }
    if (!leSupported && g_drv.btStack.IsBleEnabled()) {
        g_drv.btStack.SetBleEnabled(false);
        LogInfo("[BLE] BLE deshabilitado: el adaptador no reporta soporte LE utilizable.");
    }
    g_drv.btStack.BindTransport(transport);

    if (g_drv.bulkInHandle != 0) {
        RequestArmBulkInFromWorker();
    }

    EnterCriticalSection(&g_drv.lock);
    g_drv.adapterInfo.hciReady = true;
    LeaveCriticalSection(&g_drv.lock);
    InterlockedExchange(&g_drv.hciInitRetries, 0);
    InterlockedExchange(&g_drv.hciResetRecoveryDone, 0);
    InterlockedExchange(&g_drv.stage, USB_STAGE_READY);
    InterlockedExchange(&g_drv.adapterChangedForUi, 1);

    LogInfo("[BT] Adaptador listo para escaneo y enlace Bluetooth.");
    ShowConsoleNotification(LT(LT_BT_ADAPTER_READY));
    return true;
}

static void ParseInquiryEvent(const u8* evt, u16 len, BtDiscoveredDevice* list, int& count) {
    if (!evt || len < 3) return;
    if (evt[0] == HCI_EVT_INQUIRY_RESULT) {
        const u8 num = evt[2];
        const u16 needed = static_cast<u16>(3u + static_cast<u16>(num) * 14u);
        if (needed <= len) {
            for (u8 i = 0; i < num; ++i) {
                // Inquiry Result: registros INTERCALADOS de 14 bytes:
                // BD_ADDR(6), PSRM(1), period_mode(1), pscan_mode(1),
                // Class_of_Device(3), Clock_Offset(2).
                // Antes se leian como si fueran matrices separadas
                // (todos los BD_ADDR, luego todos los PSRM...), con lo que
                // la direccion y los parametros salian basura para los
                // dispositivos que no mandan EIR (PS3, Switch Pro, etc.).
                const u16 base = static_cast<u16>(3u + static_cast<u16>(i) * 14u);
                const u16 codOff = static_cast<u16>(base + 9u);
                const u16 clkOff = static_cast<u16>(base + 12u);
                int idx = FindOrAddDiscovered(list, count, kMaxBtScanDevices, &evt[base]);
                if (idx >= 0) {
                    list[idx].pageScanRepMode = evt[base + 6u];
                    list[idx].classOfDevice   = BT_READ_LE24(&evt[codOff]);
                    list[idx].clockOffset     = BT_READ_LE16(&evt[clkOff]);
                    list[idx].isAudioDevice   = IsAudioClassOfDevice(list[idx].classOfDevice);
                }
            }
        }
    } else if (evt[0] == HCI_EVT_INQUIRY_RESULT_RSSI) {
        const u8 num = evt[2];
        const u16 payloadLen = static_cast<u16>(len - 3u);
        const u16 entry = (num > 0u) ? static_cast<u16>(payloadLen / num) : 0u;
        // Formato normal: 14 bytes/entrada. Variante antigua Silicon Wave:
        // 15 bytes con un pscan_mode extra despues de period_mode.
        if (num > 0u && (entry == 14u || entry == 15u) &&
            static_cast<u32>(entry) * num <= payloadLen) {
            for (u8 i = 0; i < num; ++i) {
                const u16 base = static_cast<u16>(3u + static_cast<u16>(i) * entry);
                const u16 codOff = static_cast<u16>(base + ((entry == 15u) ? 9u : 8u));
                const u16 clkOff = static_cast<u16>(base + ((entry == 15u) ? 12u : 11u));
                const u16 rssiOff = static_cast<u16>(base + entry - 1u);
                int idx = FindOrAddDiscovered(list, count, kMaxBtScanDevices, &evt[base]);
                if (idx >= 0) {
                    list[idx].pageScanRepMode = evt[base + 6u];
                    list[idx].classOfDevice   = BT_READ_LE24(&evt[codOff]);
                    list[idx].clockOffset     = BT_READ_LE16(&evt[clkOff]);
                    list[idx].rssi            = static_cast<signed char>(evt[rssiOff]);
                    list[idx].hasRssi         = true;
                    list[idx].isAudioDevice   = IsAudioClassOfDevice(list[idx].classOfDevice);
                }
            }
        }
    } else if (evt[0] == HCI_EVT_EXT_INQUIRY_RESULT && len >= 17u) {
        int idx = FindOrAddDiscovered(list, count, kMaxBtScanDevices, &evt[3]);
        if (idx >= 0) {
            list[idx].pageScanRepMode = evt[9];
            list[idx].classOfDevice   = BT_READ_LE24(&evt[11]);
            list[idx].clockOffset     = BT_READ_LE16(&evt[14]);
            list[idx].rssi            = static_cast<signed char>(evt[16]);
            list[idx].hasRssi         = true;
            list[idx].isAudioDevice   = IsAudioClassOfDevice(list[idx].classOfDevice);

            bool gotName = false;
            char eirName[64];
            if (len > 17u) {
                TryExtractEirName(&evt[17], static_cast<int>(len - 17u), eirName, sizeof(eirName), gotName);
            }
            if (gotName) {
                _snprintf(list[idx].name, sizeof(list[idx].name), "%s", eirName);
                list[idx].name[sizeof(list[idx].name) - 1] = '\0';
                list[idx].nameResolved = true;
            }
        }
    }
}

static bool ResolveRemoteDeviceName(BtDiscoveredDevice& dev) {
    u8 params[10];
    memcpy(&params[0], dev.bdAddr, 6);
    params[6] = dev.pageScanRepMode;
    params[7] = 0x00u;
    params[8] = 0x00u;
    params[9] = 0x00u;

    u8 cmdStatus = 0xFFu;
    if (!SendHciCommandAndWaitStatus(HCI_OP_REMOTE_NAME_REQ, params, sizeof(params), &cmdStatus, 1200) ||
        cmdStatus != 0x00u) {
        return false;
    }

    DWORD elapsed = 0;
    while (elapsed < 1500) {
        if (InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
            InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0 ||
            InterlockedCompareExchange(&g_drv.scanCancelRequested, 0, 0) != 0) {
            SubmitHciCommandEp0(HCI_OP_REMOTE_NAME_CANCEL, dev.bdAddr, 6, 500);
            return false;
        }
        u8 evt[kHciEvtMaxBytes];
        u16 len = 0;
        int evBudget = 32;
        while (evBudget-- > 0 && PopHciEvent(evt, len, sizeof(evt))) {
            if (evt[0] == HCI_EVT_REMOTE_NAME_COMPLETE && len >= 9) {
                if (memcmp(&evt[3], dev.bdAddr, 6) == 0) {
                    if (evt[2] == 0x00u && len > 9) {
                        char clean[64];
                        SanitizeAsciiName(&evt[9], static_cast<int>(len - 9), clean, sizeof(clean));
                        if (clean[0] != '\0') {
                            _snprintf(dev.name, sizeof(dev.name), "%s", clean);
                            dev.name[sizeof(dev.name) - 1] = '\0';
                            dev.nameResolved = true;
                            return true;
                        }
                    }
                    return false;
                }
            } else {
                g_drv.btStack.OnHciEvent(evt, len);
            }
        }
        {
            u8 acl[kAclMaxBytes];
            u16 aclLen = 0;
            for (int budget = 0; budget < 32 && PopAclPacket(acl, aclLen, sizeof(acl)); ++budget) {
                g_drv.btStack.OnAclPacket(acl, aclLen);
            }
        }
        g_drv.btStack.Tick(20u);
        Sleep(20);
        elapsed += 20;
    }

    SubmitHciCommandEp0(HCI_OP_REMOTE_NAME_CANCEL, dev.bdAddr, 6, 500);
    Sleep(50);
    return false;
}

static void RunBluetoothDiscoveryScan() {
    InterlockedExchange(&g_drv.scanCancelRequested, 0);

    // Asegurar pipes Interrupt IN (EP 0x83) y Bulk IN activos antes de iniciar Inquiry
    if (InterlockedCompareExchange(&g_drv.intrArmed, 0, 0) == 0) {
        InterlockedExchange(&g_drv.consecutiveIntrErrors, 0);
        RequestArmInterruptInFromWorker();
        Sleep(100); // Dejar asentar el pipe Interrupt IN antes del primer Inquiry
    }
    if (g_drv.bulkInHandle != 0 && InterlockedCompareExchange(&g_drv.bulkInArmed, 0, 0) == 0) {
        InterlockedExchange(&g_drv.consecutiveBulkInErrors, 0);
        RequestArmBulkInFromWorker();
    }

    // Detener escaneo BLE previo antes de iniciar HCI_Inquiry BR/EDR.
    if (BleLink_IsScanning()) {
        BleLink_StopScan();
    }

    // Si un escaneo previo expiró sin Inquiry Complete (0x01), cancelar limpiamente antes de relanzar
    if (InterlockedExchange(&g_drv.lastInquiryTimedOut, 0) != 0) {
        u8 cancelEvt[kHciEvtMaxBytes];
        u16 cancelLen = 0;
        SendHciCommandAndWaitComplete(HCI_OP_INQUIRY_CANCEL_REQ, NULL, 0, cancelEvt, cancelLen, 900);
        Sleep(50);
    }

    FlushHciEvents();

    EnterCriticalSection(&g_drv.lock);
    InterlockedExchange(&g_drv.discoveredCount, 0);
    memset(g_drv.discovered, 0, sizeof(g_drv.discovered));
    LeaveCriticalSection(&g_drv.lock);

    LogInfo("[BT] Iniciando escaneo Bluetooth (HCI_Inquiry ~7.68s, modo 0x00, max %d disp)...", kMaxBtScanDevices);

    // HCI_Inquiry (0x0401): GIAC LAP 0x9E8B33 en LE {0x33,0x8B,0x9E}, duracion 0x06 (~7.68s), respuestas ilimitadas 0x00
    static const u8 kInquiryParams[5] = { 0x33u, 0x8Bu, 0x9Eu, 0x06u, 0x00u };
    u8 cmdStatus = 0xFFu;
    if (!SendHciCommandAndWaitStatus(HCI_OP_INQUIRY_REQ, kInquiryParams, sizeof(kInquiryParams), &cmdStatus, 1800) ||
        cmdStatus != 0x00u) {
        u8 retryCancelEvt[kHciEvtMaxBytes];
        u16 retryCancelLen = 0;
        SendHciCommandAndWaitComplete(HCI_OP_INQUIRY_CANCEL_REQ, NULL, 0, retryCancelEvt, retryCancelLen, 700);
        FlushHciEvents();
        cmdStatus = 0xFFu;
        if (!SendHciCommandAndWaitStatus(HCI_OP_INQUIRY_REQ, kInquiryParams, sizeof(kInquiryParams), &cmdStatus, 1800) ||
            cmdStatus != 0x00u) {
            LogError("[BT] HCI_Inquiry rechazo inicio (status=0x%02X).", static_cast<unsigned>(cmdStatus));
            ShowConsoleNotification(LT(LT_BT_SCAN_ERROR));
            InterlockedExchange(&g_drv.scanning, 0);
            InterlockedExchange(&g_drv.recoverRequested, 1);
            return;
        }
    }

    BtDiscoveredDevice found[kMaxBtScanDevices];
    int foundCount = 0;
    memset(found, 0, sizeof(found));

    bool inquiryComplete = false;
    DWORD elapsed = 0;
    while (!inquiryComplete && elapsed < 13000) {
        if (InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
            InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0) {
            break;
        }
        if (InterlockedCompareExchange(&g_drv.scanCancelRequested, 0, 0) != 0) {
            u8 dummyEvt[kHciEvtMaxBytes];
            u16 dummyLen = 0;
            SendHciCommandAndWaitComplete(HCI_OP_INQUIRY_CANCEL_REQ, NULL, 0, dummyEvt, dummyLen, 800);
            inquiryComplete = true;
            break;
        }

        u8 evt[kHciEvtMaxBytes];
        u16 len = 0;
        int evBudget = 32;
        while (evBudget-- > 0 && PopHciEvent(evt, len, sizeof(evt))) {
            if (evt[0] == HCI_EVT_INQUIRY_RESULT ||
                evt[0] == HCI_EVT_INQUIRY_RESULT_RSSI ||
                evt[0] == HCI_EVT_EXT_INQUIRY_RESULT) {
                ParseInquiryEvent(evt, len, found, foundCount);
            } else if (evt[0] == HCI_EVT_INQUIRY_COMPLETE) {
                inquiryComplete = true;
                break;
            } else {
                g_drv.btStack.OnHciEvent(evt, len);
            }
        }
        {
            u8 acl[kAclMaxBytes];
            u16 aclLen = 0;
            for (int budget = 0; budget < 32 && PopAclPacket(acl, aclLen, sizeof(acl)); ++budget) {
                g_drv.btStack.OnAclPacket(acl, aclLen);
            }
        }
        g_drv.btStack.Tick(25u);
        if (!inquiryComplete) {
            Sleep(25);
            elapsed += 25;
        }
    }

    if (!inquiryComplete &&
        InterlockedCompareExchange(&g_drv.removing, 0, 0) == 0 &&
        InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) == 0) {
        LogError("[BT] Timeout en HCI_Inquiry; enviando HCI_Inquiry_Cancel.");
        ShowConsoleNotification(LT(LT_BT_SCAN_TIMEOUT));
        InterlockedExchange(&g_drv.lastInquiryTimedOut, 1);
        u8 dummyEvt[kHciEvtMaxBytes];
        u16 dummyLen = 0;
        if (SendHciCommandAndWaitComplete(HCI_OP_INQUIRY_CANCEL_REQ, NULL, 0, dummyEvt, dummyLen, 800) &&
            dummyLen >= 6 && dummyEvt[5] == 0x00u) {
            InterlockedExchange(&g_drv.lastInquiryTimedOut, 0);
        }
    } else {
        InterlockedExchange(&g_drv.lastInquiryTimedOut, 0);
    }

    // Second pass: si el primer Inquiry no encontro nada, reintentar una vez con
    // una ventana mas larga. Esto evita el clasico "el primer escaneo no ve nada".
    if (foundCount == 0 &&
        InterlockedCompareExchange(&g_drv.removing, 0, 0) == 0 &&
        InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) == 0 &&
        InterlockedCompareExchange(&g_drv.scanCancelRequested, 0, 0) == 0) {
        LogInfo("[BT] Primer Inquiry sin resultados; segundo intento de escaneo (10.24 s)...");
        FlushHciEvents();
        Sleep(200);
        static const u8 kRetryParams[5] = { 0x33u, 0x8Bu, 0x9Eu, 0x08u, 0x00u };
        u8 retryStatus = 0xFFu;
        if (SendHciCommandAndWaitStatus(HCI_OP_INQUIRY_REQ, kRetryParams, sizeof(kRetryParams), &retryStatus, 1800) &&
            retryStatus == 0x00u) {
            bool retryComplete = false;
            DWORD retryElapsed = 0;
            while (!retryComplete && retryElapsed < 16000) {
                if (InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
                    InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0 ||
                    InterlockedCompareExchange(&g_drv.scanCancelRequested, 0, 0) != 0) {
                    u8 cancelEvt[kHciEvtMaxBytes];
                    u16 cancelLen = 0;
                    SendHciCommandAndWaitComplete(HCI_OP_INQUIRY_CANCEL_REQ, NULL, 0, cancelEvt, cancelLen, 800);
                    break;
                }
                u8 evt[kHciEvtMaxBytes];
                u16 len = 0;
                int evBudget = 32;
                while (evBudget-- > 0 && PopHciEvent(evt, len, sizeof(evt))) {
                    if (evt[0] == HCI_EVT_INQUIRY_RESULT ||
                        evt[0] == HCI_EVT_INQUIRY_RESULT_RSSI ||
                        evt[0] == HCI_EVT_EXT_INQUIRY_RESULT) {
                        ParseInquiryEvent(evt, len, found, foundCount);
                    } else if (evt[0] == HCI_EVT_INQUIRY_COMPLETE) {
                        retryComplete = true;
                        break;
                    } else {
                        g_drv.btStack.OnHciEvent(evt, len);
                    }
                }
                {
                    u8 acl[kAclMaxBytes];
                    u16 aclLen = 0;
                    for (int budget = 0; budget < 32 && PopAclPacket(acl, aclLen, sizeof(acl)); ++budget) {
                        g_drv.btStack.OnAclPacket(acl, aclLen);
                    }
                }
                g_drv.btStack.Tick(25u);
                if (!retryComplete) {
                    Sleep(25);
                    retryElapsed += 25;
                }
            }
            if (!retryComplete) {
                u8 cancelEvt[kHciEvtMaxBytes];
                u16 cancelLen = 0;
                SendHciCommandAndWaitComplete(HCI_OP_INQUIRY_CANCEL_REQ, NULL, 0, cancelEvt, cancelLen, 800);
            }
            InterlockedExchange(&g_drv.lastInquiryTimedOut, 0);
        }
    }

    // Obtener nombre legible vía HCI_Remote_Name_Request (0x0419) para los que no vinieron con EIR
    int resolvedAttempts = 0;
    for (int i = 0; i < foundCount; ++i) {
        if (InterlockedCompareExchange(&g_drv.removing, 0, 0) != 0 ||
            InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) != 0 ||
            InterlockedCompareExchange(&g_drv.scanCancelRequested, 0, 0) != 0) {
            break;
        }
        if (!found[i].nameResolved && resolvedAttempts < 6) {
            ++resolvedAttempts;
            ResolveRemoteDeviceName(found[i]);
        }
        LogInfo("[BT] Encontrado: %s [%s] CoD=0x%06X",
                found[i].name,
                found[i].macStr,
                static_cast<unsigned>(found[i].classOfDevice));
    }

    EnterCriticalSection(&g_drv.lock);
    if (foundCount > 0) {
        memcpy(g_drv.discovered, found, static_cast<size_t>(foundCount) * sizeof(BtDiscoveredDevice));
    }
    InterlockedExchange(&g_drv.discoveredCount, static_cast<LONG>(foundCount));
    LeaveCriticalSection(&g_drv.lock);

    InterlockedExchange(&g_drv.scanning, 0);
    LogInfo("[BT] Escaneo Bluetooth completado. Total dispositivos: %d.", foundCount);

    wchar_t toast[96];
    _snwprintf(toast, 95, LT(LT_BT_SCAN_DONE), foundCount);
    toast[95] = L'\0';
    ShowConsoleNotification(toast);
}

static DWORD WINAPI HciWorkerThreadProc(LPVOID lpParam) {
    UsbBtDriver* self = reinterpret_cast<UsbBtDriver*>(lpParam);
    if (self) {
        self->WorkerThreadLoop();
    }
    return 0;
}

} // namespace

#endif // _XBOX

// Pausa global leida por el hilo trabajador (que es estatico y no tiene `this`).
static volatile LONG g_btTitlePauseUntil = 0;

void UsbBtDriver::SetAppsDir(const char* appsDir) {
    char previous[260];
    _snprintf(previous, sizeof(previous), "%s", g_drv.appsDir);
    previous[sizeof(previous) - 1] = '\0';
    if (appsDir) {
        _snprintf(g_drv.appsDir, sizeof(g_drv.appsDir) - 1, "%s", appsDir);
        g_drv.appsDir[sizeof(g_drv.appsDir) - 1] = '\0';
    } else {
        g_drv.appsDir[0] = '\0';
    }
    // Si la ruta llega tarde (p. ej. tras montar el disco) y el adaptador aun
    // no esta listo, permitir que el bucle de inicializacion vuelva a buscar
    // el firmware en la ruta nueva en lugar de quedarse en "no listo".
    if (strcmp(previous, g_drv.appsDir) != 0 &&
        !g_drv.adapterInfo.hciReady &&
        InterlockedCompareExchange(&g_drv.stage, 0, 0) == USB_STAGE_HCI_INIT) {
        InterlockedExchange(&g_drv.hciInitRetries, 0);
        InterlockedExchange(&g_drv.hciResetRecoveryDone, 0);
        InterlockedExchange(&g_drv.adapterChangedForUi, 1);
        LogInfo("[BT-FW] Ruta de datos actualizada (%s); se reintentara la carga de firmware.",
                g_drv.appsDir);
    }
}

UsbBtDriver::UsbBtDriver()
    : m_initialized(0),
      m_shuttingDown(0),
      m_titlePauseUntil(0),
      m_audioCapture(NULL),
      m_bootGuardEnabled(true),
      m_bootGuardSeconds(20) {
}

void UsbBtDriver::PauseForTitleChange(unsigned int ms) {
    if (ms == 0u) ms = 1u;
    const LONG until = static_cast<LONG>(GetTickCount() + ms);
    InterlockedExchange(&m_titlePauseUntil, until);
    InterlockedExchange(&g_btTitlePauseUntil, until);
}

void UsbBtDriver::BindAudioCapture(AudioCapture* capture) {
    m_audioCapture = capture;
#ifdef _XBOX
    g_drv.audioCapture = capture;
#endif
}

void UsbBtDriver::StopAudioForExit() {
#ifdef _XBOX
    __try {
        g_drv.btStack.StopStreamOnError("salida Manager");
        // Desconectar el ACL de audio para liberar el dongle antes de Aurora.
        // Los slots HID son independientes y siguen enlazados.
        g_drv.btStack.CancelOrDisconnect();
        LogInfo("[BT-AUDIO] Stream y ACL de audio detenidos antes de lanzar Aurora.");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
#endif
}

void UsbBtDriver::PauseAudioForTitleExit(unsigned int pauseMs) {
#ifdef _XBOX
    __try {
        const DWORD until = GetTickCount() + static_cast<DWORD>(pauseMs ? pauseMs : 7000u);
        InterlockedExchange(&g_drv.audioExitPauseUntilMs, static_cast<LONG>(until ? until : 1u));
        LogInfo("[BT-AUDIO] A2DP pausado %u ms por transicion de titulo (ACL BT activo).",
                static_cast<unsigned>(pauseMs ? pauseMs : 7000u));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
#else
    (void)pauseMs;
#endif
}

void UsbBtDriver::SetOhciRescanEnabled(bool enabled) {
#ifdef _XBOX
    (void)enabled;
    // Nunca tocar registros OHCI: en ABadAvatar/XeUnshackle un SetPortReset
    // sobre un puerto equivocado deja la consola sin Wi-Fi y desconecta la
    // unidad USB. Se mantiene el ajuste por compatibilidad, pero sin efecto.
    InterlockedExchange(&g_ohciRescanEnabled, 0);
    LogInfo("[BT-COLD] Rescan OHCI IGNORADO: deshabilitado por seguridad "
            "(Wi-Fi y unidades USB intactos).");
#else
    (void)enabled;
#endif
}

void UsbBtDriver::SetBleEnabled(bool enabled) {
#ifdef _XBOX
    g_preInitBleEnabled = enabled;
    if (!g_drv.adapterInfo.hciReady) {
        // Guardar la preferencia y aplicarla recien al terminar la secuencia
        // HCI (Reset + firmware). No tocar el stack BLE antes.
        LogInfo("[BLE] Experimental %s (se aplicara al completar HCI).",
                enabled ? "ACTIVADO" : "desactivado");
        return;
    }
    if (enabled && g_drv.adapterInfo.hciReady &&
        ((g_drv.adapterInfo.profile.quirks & BT_QUIRK_CSR_FAKE_CLONE) != 0 ||
         g_drv.adapterInfo.hciVersion < 0x06u)) {
        LogInfo("[BLE] Omitido para este adaptador (CSR clone o HCI < 4.0).");
        enabled = false;
    }
    g_drv.btStack.SetBleEnabled(enabled);
    LogInfo("[BLE] Experimental %s (solo escaneo LE; BR/EDR intacto).",
            enabled ? "ACTIVADO" : "desactivado");
#else
    (void)enabled;
#endif
}

void UsbBtDriver::SetAudioQuality(u8 quality) {
#ifdef _XBOX
    g_preInitAudioQuality = (quality != 0u) ? 1u : 0u;
    g_drv.btStack.SetAudioQuality(quality);
    LogInfo("[BT-AUDIO] Calidad %s (0=validada bp38, 1=HQ).",
            (quality != 0u) ? "HQ" : "validada");
#else
    (void)quality;
#endif
}

void UsbBtDriver::SetAudioLowLatency(bool enabled) {
#ifdef _XBOX
    InterlockedExchange(&g_audioLowLatency, enabled ? 1 : 0);
    LogInfo("[BT-AUDIO] Modo %s (buffers %s).",
            enabled ? "baja latencia" : "prioridad calidad",
            enabled ? "~21 ms" : "~32-43 ms");
#else
    (void)enabled;
#endif
}

void UsbBtDriver::SetBootGuard(bool enabled, unsigned int seconds) {
    m_bootGuardEnabled = enabled;
    if (seconds < 8u)  seconds = 8u;
    if (seconds > 60u) seconds = 60u;
    m_bootGuardSeconds = seconds;
#ifdef _XBOX
    LogInfo("[BT-BOOT] Guard de arranque %s (%u s).",
            enabled ? "ACTIVADO" : "desactivado", seconds);
#endif
}

bool UsbBtDriver::IsBootGuardReady() const {
#ifdef _XBOX
    if (InterlockedCompareExchange(&g_drv.bootGuardEnabled, 0, 0) == 0) return true;
    return InterlockedCompareExchange(&g_drv.bootGuardReady, 0, 0) != 0;
#else
    return true;
#endif
}

void UsbBtDriver::SetColdPort(unsigned char ctrl, unsigned char port) {
#ifdef _XBOX
    g_preInitColdCtrl = ctrl;
    g_preInitColdPort = port;
    g_drv.coldCtrl = ctrl;
    g_drv.coldPort = port;
    InterlockedExchange(&g_drv.coldPortValid,
                        (ctrl != 0xFFu && port != 0xFFu) ? 1 : 0);
    InterlockedExchange(&g_drv.coldPortResetDone, 0);
    if (ctrl != 0xFFu && port != 0xFFu) {
        LogInfo("[BT-COLD] Puerto recordado del dongle: c=%u p=%u.",
                static_cast<unsigned>(ctrl), static_cast<unsigned>(port));
    }
#else
    (void)ctrl; (void)port;
#endif
}

bool UsbBtDriver::GetLearnedPort(unsigned char& ctrl, unsigned char& port) {
#ifdef _XBOX
    if (InterlockedCompareExchange(&g_drv.learnedPortValid, 0, 0) == 0) {
        return false;
    }
    ctrl = g_drv.learnedCtrl;
    port = g_drv.learnedPort;
    InterlockedExchange(&g_drv.learnedPortValid, 0);
    return (ctrl != 0xFFu && port != 0xFFu);
#else
    (void)ctrl; (void)port;
    return false;
#endif
}

static bool BootGuardReadyNow() {
#ifdef _XBOX
    if (InterlockedCompareExchange(&g_drv.bootGuardEnabled, 0, 0) == 0) return true;
    if (InterlockedCompareExchange(&g_drv.bootGuardReady, 0, 0) != 0) return true;
    const DWORD now = GetTickCount();
    if (static_cast<LONG>(now - g_drv.bootGuardUntilMs) < 0) return false;
    InterlockedExchange(&g_drv.bootGuardReady, 1);
    if (InterlockedExchange(&g_drv.bootGuardLogged, 1) == 0) {
        LogInfo("[BT-BOOT] Guard liberado a t=%u ms: logo superado; iniciando HCI y reconexion BT.",
                static_cast<unsigned>(now));
    }
    return true;
#else
    return true;
#endif
}

void UsbBtDriver::WorkerThreadLoop() {
#ifdef _XBOX
    __try {
        g_drv.workerStartTicks = GetTickCount();
        while (InterlockedCompareExchange(&g_drv.workerRunning, 0, 0) != 0 &&
               InterlockedCompareExchange(&g_drv.shuttingDown, 0, 0) == 0) {

            // Desconexion solicitada desde el Manager: se procesa SIEMPRE,
            // aunque el worker este en pausa de titulo o el adaptador no este
            // READY (antes solo se miraba en READY y el boton era "adorno").
            if (InterlockedExchange(&g_drv.disconnectPadsRequested, 0) != 0) {
                const u32 n = BtHid_DisconnectAll();
                BleHogp_RequestDisconnect();
                LogInfo("[BT-HID] Desconexion solicitada desde el Manager: %u mando(s).",
                        static_cast<unsigned>(n));
            }

            // Pausa por cambio de titulo: no tocar el dongle mientras Aurora
            // esta arrancando. Evita HCI_Reset sin respuesta + cuelgue.
            {
                static bool pauseLogged = false;
                const DWORD pauseUntil = static_cast<DWORD>(
                    InterlockedCompareExchange(&g_btTitlePauseUntil, 0, 0));
                const LONG stageNow = InterlockedCompareExchange(&g_drv.stage, 0, 0);
                // La pausa SOLO aplica si el adaptador se esta (re)iniciando.
                // Si ya esta READY (audio/HID activos), NO se pausa: pausar el
                // worker mataba el streaming A2DP al cambiar de titulo.
                const bool reinitStage =
                    (stageNow == USB_STAGE_NONE || stageNow == USB_STAGE_HCI_INIT ||
                     stageNow == USB_STAGE_ERROR);
                if (pauseUntil != 0u && reinitStage) {
                    if (static_cast<LONG>(GetTickCount() - pauseUntil) < 0) {
                        if (!pauseLogged) {
                            pauseLogged = true;
                            LogInfo("[BT] Pausa por cambio de titulo activa; no se toca el dongle (hasta t=%u).",
                                    static_cast<unsigned>(pauseUntil));
                        }
                        Sleep(50);
                        continue;
                    }
                    InterlockedExchange(&g_btTitlePauseUntil, 0);
                    if (pauseLogged) {
                        pauseLogged = false;
                        LogInfo("[BT] Pausa por titulo terminada; reanudando USB/BT.");
                    }
                    if (InterlockedCompareExchange(&g_drv.stage, 0, 0) == USB_STAGE_ERROR) {
                        InterlockedExchange(&g_drv.stage, USB_STAGE_NONE);
                    }
                } else if (pauseUntil != 0u) {
                    // Enlace ya activo: se ignora la pausa para no cortar audio.
                    InterlockedExchange(&g_btTitlePauseUntil, 0);
                    if (pauseLogged) {
                        pauseLogged = false;
                        LogInfo("[BT] Pausa de titulo omitida: enlace ya activo.");
                    }
                }
            }

            const bool bootReady = BootGuardReadyNow();
            if (bootReady &&
                g_drv.forceDetachDevice != NULL &&
                InterlockedCompareExchange(&g_drv.stage, 0, 0) == USB_STAGE_ERROR &&
                g_drv.device == g_drv.forceDetachDevice &&
                static_cast<LONG>(GetTickCount() - g_drv.forceDetachAtMs) >= 0) {
                void* devToDrop = g_drv.forceDetachDevice;
                g_drv.forceDetachDevice = NULL;
                InterlockedExchange(&g_drv.hciResetRecoveryDone, 0);
                InterlockedExchange(&g_drv.hciInitRetries, 0);
                LogInfo("[BT] El reset USB no re-enumero el dongle; cerrando el nodo y reintentando cold-probe.");
                UsbdRemoveDeviceCb(devToDrop);
            }

            if (InterlockedExchange(&g_drv.attachLogPending, 0) != 0) {
                BtAdapterInfo snap;
                GetAdapterInfo(snap);
                LogInfo("[BT] Adaptador USB-HCI acoplado: VID=0x%04X PID=0x%04X (%s) | EP Intr=0x%02X (%uB) | BulkIn=0x%02X(h=0x%08X) BulkOut=0x%02X(h=0x%08X)",
                        static_cast<unsigned>(snap.vendorId),
                        static_cast<unsigned>(snap.productId),
                        snap.profile.name ? snap.profile.name : "Generico",
                        static_cast<unsigned>(snap.intrInAddr),
                        static_cast<unsigned>(snap.intrInMaxPkt),
                        static_cast<unsigned>(snap.bulkInAddr),
                        static_cast<unsigned>(g_drv.bulkInHandle),
                        static_cast<unsigned>(snap.bulkOutAddr),
                        static_cast<unsigned>(g_drv.bulkOutHandle));
            }

            if (InterlockedExchange(&g_drv.xinObsPending, 0) != 0) {
                LogInfo("[XBOX-OBS] VID=0x%04X PID=0x%04X devClass=0x%02X/0x%02X/0x%02X (nativo, no reclamado)",
                        static_cast<unsigned>(g_drv.xinObsVid),
                        static_cast<unsigned>(g_drv.xinObsPid),
                        static_cast<unsigned>(g_drv.xinObsDevClass),
                        static_cast<unsigned>(g_drv.xinObsDevSub),
                        static_cast<unsigned>(g_drv.xinObsDevProto));
            }

            if (InterlockedExchange(&g_drv.hidObsPending, 0) != 0) {
                LogInfo("[HID-OBS] VID=0x%04X PID=0x%04X class=0x03/%02X/%02X (no reclamado; driver nativo intacto)",
                        static_cast<unsigned>(g_drv.hidObsVid),
                        static_cast<unsigned>(g_drv.hidObsPid),
                        static_cast<unsigned>(g_drv.hidObsSub),
                        static_cast<unsigned>(g_drv.hidObsProto));
            }

            if (InterlockedExchange(&g_drv.detachLogPending, 0) != 0) {
                LogInfo("[BT] Adaptador USB Bluetooth desconectado de forma segura.");
                ShowConsoleNotification(LT(LT_BT_DISCONNECTED));
            }

            if (InterlockedExchange(&g_drv.errorLogPending, 0) != 0) {
                LONG err = InterlockedCompareExchange(&g_drv.lastUsbError, 0, 0);
                if (err != 0) {
                    SetDriverLastError(static_cast<u32>(err), "Error USB-HCI: 0x%08X", static_cast<unsigned>(err));
                    LogError("[BT] Error USB-HCI reportado: 0x%08X", static_cast<unsigned>(err));
                    ShowConsoleNotification(LT(LT_BT_ERROR));
                }
            }

            if (InterlockedExchange(&g_drv.bulkErrorPending, 0) != 0) {
                LONG bErr = InterlockedCompareExchange(&g_drv.lastBulkError, 0, 0);
                LogError("[BT-ACL-RX] Error Bulk IN transitorio: 0x%08X", static_cast<unsigned>(bErr));
            }

            LONG curStage = InterlockedCompareExchange(&g_drv.stage, 0, 0);
            if ((curStage == USB_STAGE_HCI_INIT || curStage == USB_STAGE_READY) &&
                InterlockedCompareExchange(&g_drv.intrArmed, 0, 0) == 0 &&
                InterlockedCompareExchange(&g_drv.removing, 0, 0) == 0 &&
                g_drv.device != NULL && g_drv.intrTrb.endpoint != 0) {
                InterlockedExchange(&g_drv.consecutiveIntrErrors, 0);
                RequestArmInterruptInFromWorker();
            }
            if ((curStage == USB_STAGE_READY) &&
                g_drv.bulkInHandle != 0 &&
                InterlockedCompareExchange(&g_drv.bulkInArmed, 0, 0) == 0 &&
                InterlockedCompareExchange(&g_drv.removing, 0, 0) == 0 &&
                g_drv.device != NULL) {
                InterlockedExchange(&g_drv.consecutiveBulkInErrors, 0);
                RequestArmBulkInFromWorker();
            }

            if (curStage == USB_STAGE_HCI_INIT) {
                if (!bootReady) {
                    if (InterlockedExchange(&g_drv.bootWaitLogged, 1) == 0) {
                        LogInfo("[BT-BOOT] Adaptador retenido: esperando a que pase el logo de Xbox "
                                "antes de inicializar HCI.");
                    }
                } else if (!RunHciInitializationSequence()) {
                    const LONG retry = InterlockedIncrement(&g_drv.hciInitRetries);
                    if (retry == 1) {
                        LogInfo("[BT] Reintentando inicializacion HCI en 800 ms (1/2)...");
                        Sleep(800);
                    } else if (g_drv.device != NULL && g_drv.p_ResetDevice != NULL &&
                               InterlockedCompareExchange(&g_drv.hciResetRecoveryDone, 1, 0) == 0) {
                        LogInfo("[BT] HCI sin respuesta tras reintento; aplicando reset USB quirurgico de recuperacion...");
                        void* devToReset = g_drv.device;
                        g_drv.nextColdProbeMs = (GetTickCount() - g_drv.workerStartTicks) + 4500u;
                        g_drv.forceDetachDevice = devToReset;
                        g_drv.forceDetachAtMs = GetTickCount() + 2500u;
                        InterlockedExchange(&g_drv.stage, USB_STAGE_ERROR);
                        __try {
                            ResetDeviceSerialized(devToReset);
                        } __except (EXCEPTION_EXECUTE_HANDLER) {
                        }
                    } else {
                        LogError("[BT] Error definitivo inicializando HCI (ep0St=0x%08X intrArmed=%ld lastErr=0x%08X).",
                                 static_cast<unsigned>(InterlockedCompareExchange(&g_drv.ctrlStatus, 0, 0)),
                                 InterlockedCompareExchange(&g_drv.intrArmed, 0, 0),
                                 static_cast<unsigned>(InterlockedCompareExchange(&g_drv.lastUsbError, 0, 0)));
                        ShowConsoleNotification(LT(LT_BT_ERROR_GENERIC));
                        InterlockedExchange(&g_drv.stage, USB_STAGE_ERROR);
                    }
                }
            } else if (curStage == USB_STAGE_READY) {
                if (InterlockedExchange(&g_drv.recoverRequested, 0) != 0) {
                    RecoverHciOnce();
                }
                if (InterlockedExchange(&g_drv.disconnectRequested, 0) != 0) {
                    g_drv.btStack.CancelOrDisconnect();
                }

                if (InterlockedExchange(&g_drv.disconnectPadsRequested, 0) != 0) {
                    BtHid_DisconnectAll();
                    BleHogp_RequestDisconnect();
                }

                if (InterlockedExchange(&g_drv.profileModeRequested, 0) != 0) {
                    LONG modeVal = InterlockedCompareExchange(&g_drv.pendingProfileMode, 0, 0);
                    g_drv.btStack.SetAudioProfileMode(static_cast<int>(modeVal));
                }

                if (InterlockedExchange(&g_drv.scanRequested, 0) != 0) {
                    if (InterlockedCompareExchange(&g_drv.scanning, 1, 0) == 0) {
                        RunBluetoothDiscoveryScan();
                    }
                }

                if (InterlockedExchange(&g_drv.connectRequested, 0) != 0) {
                    BtDiscoveredDevice target;
                    bool manualConnect = false;
                    EnterCriticalSection(&g_drv.lock);
                    target = g_drv.pendingConnectTarget;
                    manualConnect = (InterlockedCompareExchange(&g_drv.pendingConnectManual, 0, 0) != 0);
                    LeaveCriticalSection(&g_drv.lock);
                    if (g_drv.bulkInHandle != 0) {
                        RequestArmBulkInFromWorker();
                    }
                    g_drv.btStack.BeginConnection(target, manualConnect);
                }

                // Despachar eventos HCI y paquetes ACL L2CAP hacia la pila Fase 2.3
                // (presupuesto por vuelta: si el dongle inunda, el resto se
                // procesa en la siguiente pasada en vez de atrapar este hilo)
                u8 evt[kHciEvtMaxBytes];
                u16 evtLen = 0;
                for (int budget = 0; budget < 64 && PopHciEvent(evt, evtLen, sizeof(evt)); ++budget) {
                    g_drv.btStack.OnHciEvent(evt, evtLen);
                }

                u8 acl[kAclMaxBytes];
                u16 aclLen = 0;
                for (int budget = 0; budget < 64 && PopAclPacket(acl, aclLen, sizeof(acl)); ++budget) {
                    g_drv.btStack.OnAclPacket(acl, aclLen);
                }

                if (g_drv.pExecModule && IsMemoryAddressValid(g_drv.pExecModule)) {
                    const HANDLE curExec = *g_drv.pExecModule;
                    if (curExec != g_drv.lastExecModule) {
                        if ((curExec != NULL || g_drv.lastExecModule != NULL) &&
                            g_drv.btStack.IsStreamActive() &&
                            InterlockedCompareExchange(&g_drv.audioExitPauseUntilMs, 0, 0) == 0) {
                            LogInfo("[BT-AUDIO] Transicion de titulo detectada (0x%08X -> 0x%08X); pausando A2DP 4.5 s.",
                                    reinterpret_cast<unsigned>(g_drv.lastExecModule),
                                    reinterpret_cast<unsigned>(curExec));
                            PauseAudioForTitleExit(4500u);
                            // IMPORTANTE: aqui NO se libera el cliente MEC. Hacerlo en
                            // ABadAvatar/XeUnshackle en CADA cambio de titulo hacia que la
                            // captura se desregistrara y volviera a registrar mientras el
                            // A2DP seguia activo: el audio se entrecortaba y fallaba de forma
                            // constante en esa consola. El MEC solo se suelta en
                            // AnyLink360_PrepareExit() (salida real del Manager a Aurora),
                            // que es donde hace falta para no dejar pantalla negra.
                        }
                        g_drv.lastExecModule = curExec;
                    }
                }

                if (g_drv.btStack.IsStreamActive()) {
                    const DWORD exitPauseUntil = static_cast<DWORD>(
                        InterlockedCompareExchange(&g_drv.audioExitPauseUntilMs, 0, 0)
                    );
                    if (exitPauseUntil != 0u) {
                        const DWORD nowPause = GetTickCount();
                        const bool execLoaded = (!g_drv.pExecModule || !IsMemoryAddressValid(g_drv.pExecModule) || (*g_drv.pExecModule != NULL));
                        if (static_cast<LONG>(nowPause - exitPauseUntil) < 0 || !execLoaded) {
                            // Title transition in progress:
                            // keep BT ACL/AVDTP and HID controllers alive without touching MEC
                            // or blasting A2DP Bulk OUT packets while the new title loads.
                            // FIX-4 (crash con 2 dispositivos): drenar tambien los anillos
                            // de eventos HCI y ACL RX para que no desborden con el mando
                            // BT activo durante la pausa (antes se perdian completados y
                            // reportes).
                            u8 evtP[kHciEvtMaxBytes];
                            u16 evtPLen = 0;
                            for (int budget = 0; budget < 64 && PopHciEvent(evtP, evtPLen, sizeof(evtP)); ++budget) {
                                g_drv.btStack.OnHciEvent(evtP, evtPLen);
                            }
                            u8 aclP[kAclMaxBytes];
                            u16 aclPLen = 0;
                            for (int budget = 0; budget < 64 && PopAclPacket(aclP, aclPLen, sizeof(aclP)); ++budget) {
                                g_drv.btStack.OnAclPacket(aclP, aclPLen);
                            }
                            g_drv.btStack.Tick(20u);
                            PumpAclTx();
                            Sleep(20);
                            continue;
                        }
                        InterlockedExchange(&g_drv.audioExitPauseUntilMs, 0);
                        if (g_drv.audioCapture != NULL && !g_drv.audioCapture->IsHookInstalled()) {
                            g_drv.audioCapture->Initialize();
                        }
                        if (g_drv.audioCapture != NULL) {
                            short drainBuf[512];
                            for (int d = 0; d < 64; ++d) {
                                if (g_drv.audioCapture->ReadPcmStereo16(drainBuf, 512) < 512u) {
                                    break;
                                }
                            }
                        }
                        g_drv.pcmStageShorts = 0;
                        g_drv.a2dpNextSendQpc = GetPerfNow();
                        g_drv.lastA2dpTickMs = nowPause;
                        LogInfo("[BT-AUDIO] Transicion de titulo completada -> audio A2DP reanudado.");
                    }

                    if (!g_drv.sbcConfiguredForStream) {
                        RunSbcSelfTestOnce();
                        g_drv.sbcEncoder.Configure(
                            g_drv.btStack.GetNegotiatedSampleRate(),
                            g_drv.btStack.GetNegotiatedBitpool(),
                            g_drv.btStack.IsJointStereo()
                        );
                        g_drv.sbcEncoder.Reset();
                        g_drv.pcmStageShorts     = 0;
                        g_drv.a2dpPktsSent       = 0;
                        g_drv.a2dpPktsFailed     = 0;
                        g_drv.pcmCheckLogged     = false;
                        g_drv.a2dpPerfFreq       = GetPerfFreq();
                        g_drv.a2dpStreamStartQpc = GetPerfNow();
                        g_drv.a2dpNextSendQpc    = g_drv.a2dpStreamStartQpc;
                        g_drv.a2dpEncQpcTotal    = 0;
                        g_drv.a2dpUsbQpcTotal    = 0;
                        g_drv.a2dpCredStalls     = 0;
                        g_drv.a2dpPcmStalls      = 0;
                        g_drv.a2dpLatencyTrims   = 0;
                        g_drv.a2dpYieldStreak    = 0;
                        g_drv.a2dpStreamStartMs  = GetTickCount();
                        g_drv.a2dpPeakPcm        = 0;
                        g_drv.resamplePhase      = 0;
                        g_drv.resamplePrevL      = 0;
                        g_drv.resamplePrevR      = 0;
                        g_drv.lastA2dpTickMs     = g_drv.a2dpStreamStartMs;
                        // Vaciar todo el ring buffer de 64 KB al iniciar el stream
                        if (g_drv.audioCapture != NULL) {
                            // Re-registrar el MEC si se solto al salir a Aurora.
                            // Se hace al arrancar el A2DP (dispositivo ya conectado),
                            // no con un temporizador que competia con la carga.
                            g_drv.audioCapture->Initialize();
                            short drainBuf[512];
                            for (int d = 0; d < 64; ++d) {
                                if (g_drv.audioCapture->ReadPcmStereo16(drainBuf, 512) < 512u) {
                                    break;
                                }
                            }
                        }
                        g_drv.sbcConfiguredForStream = true;
                        g_drv.a2dpTxFailStreak       = 0;
                        g_drv.a2dpTxErrorNotified    = false;
                    }

                    DWORD nowMs = GetTickCount();
                    u32 dtMs = static_cast<u32>(nowMs - g_drv.lastA2dpTickMs);
                    if (dtMs > 100u) dtMs = 100u;
                    g_drv.lastA2dpTickMs = nowMs;
                    g_drv.btStack.Tick(dtMs);

                    const int negRate    = g_drv.btStack.GetNegotiatedSampleRate();
                    const u16 maxAcl     = g_drv.btStack.GetMaxAclDataLen();
                    const u16 mediaMtu   = g_drv.btStack.GetRemoteMediaMtu();
                    const u16 frameBytes = g_drv.sbcEncoder.GetFrameBytes();
                    const u16 aclLimit   = (maxAcl > 17u) ? static_cast<u16>(maxAcl - 17u) : 228u;
                    const u16 mtuLimit   = (mediaMtu > 13u) ? static_cast<u16>(mediaMtu - 13u) : 228u;
                    const u16 maxPayload = (aclLimit < mtuLimit) ? aclLimit : mtuLimit;
                    // fpp dinamico: 7 tramas x 89 B (joint bp38) = 623 B SBC ->
                    // 640 B ACL con cabeceras; ~18.7 ms por paquete, sostiene
                    // tiempo real pese al Sleep(1) ~14 ms de la 360.
                    int fpp = (frameBytes > 0u) ? static_cast<int>(maxPayload / frameBytes) : 5;
                    if (fpp < 1) fpp = 1;
                    if (fpp > 8) fpp = 8;
                    const int shortsNeeded = fpp * 256;

                    const LONGLONG perfFreq = (g_drv.a2dpPerfFreq > 0) ? g_drv.a2dpPerfFreq : GetPerfFreq();
                    const LONGLONG pktIntervalQpc =
                        (perfFreq * static_cast<LONGLONG>(fpp * 128)) / static_cast<LONGLONG>(negRate);
                    const LONGLONG maxDriftQpc = (perfFreq * 55LL) / 1000LL;

                    LONGLONG qpcNow = GetPerfNow();
                    if (qpcNow - g_drv.a2dpNextSendQpc > maxDriftQpc) {
                        g_drv.a2dpNextSendQpc = qpcNow;
                    }

                    const bool toneMode =
                        (InterlockedCompareExchange(&g_drv.testToneContinuous, 0, 0) != 0) ||
                        (InterlockedCompareExchange(&g_drv.testToneRemainingSamples, 0, 0) > 0);

                    // Watchdog: if MEC capture stalls across a title switch (e.g. Manager -> Aurora -> Game),
                    // transparently re-register MEC while keeping the A2DP stream alive.
                    static u32 s_lastMecFrames = 0u;
                    static DWORD s_lastMecTick = 0u;
                    const bool execPresent = (!g_drv.pExecModule || !IsMemoryAddressValid(g_drv.pExecModule) || (*g_drv.pExecModule != NULL));
                    if (!toneMode && g_drv.audioCapture != NULL && execPresent) {
                        AudioCaptureStats mSt;
                        g_drv.audioCapture->GetStats(mSt);
                        if (!mSt.hookInstalled) {
                            g_drv.audioCapture->Initialize();
                            s_lastMecFrames = 0u;
                            s_lastMecTick = nowMs;
                        } else if (mSt.capturedFrames != s_lastMecFrames) {
                            s_lastMecFrames = mSt.capturedFrames;
                            s_lastMecTick = nowMs;
                        } else if (s_lastMecTick != 0u && (nowMs - s_lastMecTick) >= 5000u) {
                            LogInfo("[BT-A2DP] MEC stalled across title transition; re-registering capture client.");
                            g_drv.audioCapture->Shutdown();
                            g_drv.audioCapture->Initialize();
                            s_lastMecFrames = 0u;
                            s_lastMecTick = nowMs;
                        }
                    }

                    // Tolerancia de "enviar ya" = medio intervalo del paquete.
                    // Con FPP grande (UB500, 18.7 ms) equivale a ~9 ms; es solo el
                    // margen para emitir un poco antes de tiempo.
                    // Con FPP chico (CSR 4.0, ACL 320B -> FPP 3, 8 ms) el Sleep(2)
                    // de la 360 dura ~14-17 ms: si solo se envia un paquete por
                    // vuelta, el ritmo se queda en ~17 ms por paquete (la mitad de
                    // lo necesario) y el audio se entrecorta. Con esta tolerancia,
                    // cuando la vuelta llega tarde se emiten 2 paquetes de golpe
                    // (hasta el limite de burst) para recuperar el tiempo perdido.
                    LONGLONG qpcEarlyTol = pktIntervalQpc / 2LL;
                    if (qpcEarlyTol > (perfFreq * 10LL) / 1000LL) {
                        qpcEarlyTol = (perfFreq * 10LL) / 1000LL;
                    }
                    bool sentAnyInBurst = false;
                    for (int burst = 0; burst < 3; ++burst) {
                        for (int budget = 0; budget < 64 && PopHciEvent(evt, evtLen, sizeof(evt)); ++budget) {
                            g_drv.btStack.OnHciEvent(evt, evtLen);
                        }
                        for (int budget = 0; budget < 64 && PopAclPacket(acl, aclLen, sizeof(acl)); ++budget) {
                            g_drv.btStack.OnAclPacket(acl, aclLen);
                        }
                        PumpAclTx();
                        if (!g_drv.btStack.IsStreamActive()) {
                            break;
                        }

                        // Real-time QPC pacing: prevents busy-spin starvation and keeps
                        // exact A2DP cadence without Sleep jitter.
                        const LONGLONG qpcLoop = GetPerfNow();
                        if (qpcLoop + qpcEarlyTol < g_drv.a2dpNextSendQpc) {
                            break;
                        }

                        if (!g_drv.btStack.CanSendMediaPacket()) {
                            ++g_drv.a2dpCredStalls;
                            break;
                        }

                        if (toneMode) {
                            FillTestToneToStage(negRate, (burst == 0) ? dtMs : 8u);
                        } else {
                            TrimCaptureBacklog();
                            if (g_drv.pcmStageShorts < shortsNeeded) {
                                AppendAudioToStage(negRate, shortsNeeded - g_drv.pcmStageShorts);
                            }
                            TrimPcmStage();
                        }

                        if (g_drv.pcmStageShorts < shortsNeeded) {
                            ++g_drv.a2dpPcmStalls;
                            break;
                        }

                        bool anyNonZeroStage = false;
                        for (int s = 0; s < shortsNeeded; ++s) {
                            int v = static_cast<int>(g_drv.pcmStage[s]);
                            if (v != 0) anyNonZeroStage = true;
                            u16 mag = static_cast<u16>((v < 0) ? -v : v);
                            if (mag > g_drv.a2dpPeakPcm) g_drv.a2dpPeakPcm = mag;
                        }

                        if (!toneMode && !g_drv.pcmCheckLogged && anyNonZeroStage) {
                            g_drv.pcmCheckLogged = true;
                            LogInfo("[AUDIO-PCM-CHECK] s0..7=%d,%d,%d,%d,%d,%d,%d,%d hex=%04X %04X %04X %04X %04X %04X %04X %04X",
                                    static_cast<int>(g_drv.pcmStage[0]),
                                    static_cast<int>(g_drv.pcmStage[1]),
                                    static_cast<int>(g_drv.pcmStage[2]),
                                    static_cast<int>(g_drv.pcmStage[3]),
                                    static_cast<int>(g_drv.pcmStage[4]),
                                    static_cast<int>(g_drv.pcmStage[5]),
                                    static_cast<int>(g_drv.pcmStage[6]),
                                    static_cast<int>(g_drv.pcmStage[7]),
                                    static_cast<unsigned>(static_cast<u16>(g_drv.pcmStage[0])),
                                    static_cast<unsigned>(static_cast<u16>(g_drv.pcmStage[1])),
                                    static_cast<unsigned>(static_cast<u16>(g_drv.pcmStage[2])),
                                    static_cast<unsigned>(static_cast<u16>(g_drv.pcmStage[3])),
                                    static_cast<unsigned>(static_cast<u16>(g_drv.pcmStage[4])),
                                    static_cast<unsigned>(static_cast<u16>(g_drv.pcmStage[5])),
                                    static_cast<unsigned>(static_cast<u16>(g_drv.pcmStage[6])),
                                    static_cast<unsigned>(static_cast<u16>(g_drv.pcmStage[7])));
                        }

                        u8 sbcOut[752];
                        u16 sbcTotalBytes = 0;
                        int encodedFrames = 0;
                        const LONGLONG tEnc0 = GetPerfNow();
                        for (int f = 0; f < fpp; ++f) {
                            u16 fb = g_drv.sbcEncoder.EncodeFrameFromPcm16(
                                g_drv.pcmStage + (f * 256),
                                sbcOut + sbcTotalBytes,
                                static_cast<u16>(sizeof(sbcOut) - sbcTotalBytes)
                            );
                            if (fb == 0) break;
                            sbcTotalBytes = static_cast<u16>(sbcTotalBytes + fb);
                            ++encodedFrames;
                        }
                        g_drv.a2dpEncQpcTotal += (GetPerfNow() - tEnc0);

                        int remShorts = g_drv.pcmStageShorts - shortsNeeded;
                        if (remShorts < 0) remShorts = 0;
                        if (remShorts > 0) {
                            memmove(g_drv.pcmStage, g_drv.pcmStage + shortsNeeded,
                                    static_cast<size_t>(remShorts) * sizeof(short));
                        }
                        g_drv.pcmStageShorts = remShorts;

                        if (sbcTotalBytes > 0 && encodedFrames > 0) {
                            u32 pcmSamples = static_cast<u32>(encodedFrames) * 128u;
                            const LONGLONG tUsb0 = GetPerfNow();
                            bool txOk = g_drv.btStack.SendA2dpMediaPacket(
                                sbcOut, sbcTotalBytes, static_cast<u8>(encodedFrames), pcmSamples
                            );
                            g_drv.a2dpUsbQpcTotal += (GetPerfNow() - tUsb0);
                            if (txOk) {
                                sentAnyInBurst = true;
                                g_drv.a2dpTxFailStreak = 0;
                                g_drv.a2dpYieldStreak  = 0;
                                g_drv.a2dpNextSendQpc += pktIntervalQpc;
                                ++g_drv.a2dpPktsSent;
                                if (g_drv.a2dpPktsSent == 50u) {
                                    LONGLONG qpcElapsed = GetPerfNow() - g_drv.a2dpStreamStartQpc;
                                    u32 dtTotal = static_cast<u32>((qpcElapsed * 1000LL) / perfFreq);
                                    u32 encAvgUs = static_cast<u32>((g_drv.a2dpEncQpcTotal * 1000000LL) / (perfFreq * 50LL));
                                    u32 usbAvgUs = static_cast<u32>((g_drv.a2dpUsbQpcTotal * 1000000LL) / (perfFreq * 50LL));
                                    LogInfo("[BT-A2DP] Streaming OK: pkts=50 dt=%ums encUs=%u usbUs=%u credW=%u credDone=%u pcmW=%u latTrim=%u rate=%dHz %s bp=%u fpp=%d frameB=%u maxAcl=%u mediaMtu=%u peakPcm=%u ring=%u sbc=%02X %02X %02X %02X %02X %02X",
                                            static_cast<unsigned>(dtTotal),
                                            static_cast<unsigned>(encAvgUs),
                                            static_cast<unsigned>(usbAvgUs),
                                            static_cast<unsigned>(g_drv.a2dpCredStalls),
                                            static_cast<unsigned>(g_drv.btStack.GetAclCompletedCount()),
                                            static_cast<unsigned>(g_drv.a2dpPcmStalls),
                                            static_cast<unsigned>(g_drv.a2dpLatencyTrims),
                                            negRate,
                                            g_drv.btStack.IsJointStereo() ? "JointStereo" : "Stereo",
                                            static_cast<unsigned>(g_drv.btStack.GetNegotiatedBitpool()),
                                            fpp,
                                            static_cast<unsigned>(frameBytes),
                                            static_cast<unsigned>(maxAcl),
                                            static_cast<unsigned>(mediaMtu),
                                            static_cast<unsigned>(g_drv.a2dpPeakPcm),
                                            static_cast<unsigned>(g_drv.audioCapture ? g_drv.audioCapture->GetBufferedFrames() : 0u),
                                            static_cast<unsigned>(sbcTotalBytes > 0 ? sbcOut[0] : 0),
                                            static_cast<unsigned>(sbcTotalBytes > 1 ? sbcOut[1] : 0),
                                            static_cast<unsigned>(sbcTotalBytes > 2 ? sbcOut[2] : 0),
                                            static_cast<unsigned>(sbcTotalBytes > 3 ? sbcOut[3] : 0),
                                            static_cast<unsigned>(sbcTotalBytes > 4 ? sbcOut[4] : 0),
                                            static_cast<unsigned>(sbcTotalBytes > 5 ? sbcOut[5] : 0));
                                }
                            } else {
                                ++g_drv.a2dpPktsFailed;
                                ++g_drv.a2dpTxFailStreak;
                                if (g_drv.a2dpTxFailStreak >= 20u && !g_drv.a2dpTxErrorNotified) {
                                    g_drv.a2dpTxErrorNotified = true;
                                    u32 usbdSt = static_cast<u32>(
                                        InterlockedCompareExchange(&g_drv.lastBulkOutUsbdStatus, 0, 0)
                                    );
                                    SetDriverLastError(
                                        usbdSt,
                                        "Stream detenido tras 20 fallos Bulk OUT (USBD_STATUS=0x%08X)",
                                        static_cast<unsigned>(usbdSt)
                                    );
                                    g_drv.btStack.StopStreamOnError("20 errores consecutivos en Bulk OUT");
                                    ShowConsoleNotification(LT(LT_BT_AUDIO_CLOSED));
                                } else {
                                    Sleep(2);
                                }
                                break;
                            }
                            // Bombear la cola ACL DENTRO del bucle de streaming.
                            // Sin esto, los paquetes A2DP se acumulaban y la cola
                            // se llenaba (20 fallos -> stream detenido).
                            PumpAclTx();
                        }
                    }

                    // Smart pacing sleep: yield cleanly without starving game/loader threads on CPU 5.
                    PumpAclTx();
                    const LONGLONG remQpc = g_drv.a2dpNextSendQpc - GetPerfNow();
                    if (!sentAnyInBurst && (remQpc > (perfFreq * 4LL) / 1000LL || ++g_drv.a2dpYieldStreak >= 12u)) {
                        g_drv.a2dpYieldStreak = 0u;
                        Sleep(2);
                    } else {
                        Sleep(1);
                    }
                    continue;
                } else {
                    g_drv.btStack.Tick(25u);
                    g_drv.sbcConfiguredForStream = false;
                }
            } else if (curStage == USB_STAGE_REMOVING) {
                if (InterlockedCompareExchange(&g_drv.removeCloseStarted, 1, 0) == 0) {
                    g_drv.btStack.Reset();
                    g_drv.btStack.ResetHidState();
                    BtHid_Reset();
                    ResetAclTxQueues();
                    for (DWORD dw = 0; dw < 250u &&
                         (InterlockedCompareExchange(&g_drv.ctrlPending, 0, 0) != 0 ||
                          InterlockedCompareExchange(&g_drv.bulkOutPending, 0, 0) != 0); dw += 10u) {
                        Sleep(10);
                    }
                    PostBtUsbdCall(BT_USBD_OP_CLOSE_BEGIN, g_drv.device, NULL, BT_USBD_TAG_NONE);
                }
                g_drv.sbcConfiguredForStream = false;
                Sleep(10);
                continue;
            } else {
                // Reset OHCI dirigido DESACTIVADO: en esta consola el puerto
                // recordado resulto ser la unidad USB y tumbaba Manager/BT.
                // Re-escaneo periódico NO invasivo del árbol USB (solo lectura) para
                // detectar el dongle si enumera tarde (p. ej. tras UsbdSecPatch.xex).
                // No se tocan registros USB, ni se resetea el bus, ni se corta corriente.
                if (curStage == USB_STAGE_NONE &&
                    g_drv.device == NULL &&
                    bootReady &&
                    InterlockedCompareExchange(&g_drv.coldBootProbeActive, 0, 0) == 0) {
                    const DWORD nowMs = GetTickCount();
                    const DWORD upMs  = nowMs - g_drv.workerStartTicks;
                    if (g_drv.coldProbeAttempts == 0) {
                        g_drv.nextColdProbeMs = 5000u;
                    }
                    if (upMs >= g_drv.nextColdProbeMs) {
                        // IMPORTANTE: no se tocan registros OHCI ni se resetean
                        // puertos USB. En ABadAvatar/XeUnshackle esos resets
                        // dejan sin Wi-Fi la consola y desconectan la unidad USB
                        // (por eso el Manager no abria en .43). Solo se usa la
                        // enumeracion estandar de USBD y, si aparece el dongle,
                        // un unico reset dirigido a ESE nodo BT.
                        ++g_drv.coldProbeAttempts;
                        const bool attached = ProbeAndAttachColdBootDongle();
                        if (!attached) {
                            if (g_drv.coldProbeAttempts == 1 ||
                                (g_drv.coldProbeAttempts % 6) == 0) {
                                LogInfo("[BT-COLD] Reintento %ld (t=%ums): sin dongle BT; seguiremos escaneando.",
                                        static_cast<long>(g_drv.coldProbeAttempts),
                                        static_cast<unsigned>(upMs));
                            }
                            if (g_drv.coldProbeAttempts == 6) {
                                ShowConsoleNotification(LT(LT_BT_USB_ADAPTER));
                            }
                            // Ventana ampliada: algunos hubs/dongles enumeran tarde.
                            // Solo lectura del arbol USB; sin resets OHCI.
                            if (g_drv.coldProbeAttempts >= 60) {
                                g_drv.nextColdProbeMs = 0x7FFFFFFFu;
                                LogInfo("[BT-COLD] Sondeo en frio detenido tras 60 intentos; "
                                        "esperando reconexion/hot-plug del dongle.");
                            } else {
                                g_drv.nextColdProbeMs = upMs + 5000u;
                            }
                        }
                    }
                }
                g_drv.sbcConfiguredForStream = false;
                if (InterlockedExchange(&g_drv.scanRequested, 0) != 0) {
                    InterlockedExchange(&g_drv.scanning, 0);
                }
                InterlockedExchange(&g_drv.connectRequested, 0);
                InterlockedExchange(&g_drv.disconnectRequested, 0);
            }

            const bool aclBusy =
                (InterlockedCompareExchange(&g_drv.bulkOutPending, 0, 0) != 0) ||
                (g_hidTxHead != g_hidTxTail) || (g_audioTxHead != g_audioTxTail);
            const bool hidActive = (BtHid_GetDeviceCount() > 0u) || BleHogp_IsPadReady();
            PumpAclTx();
            Sleep(g_drv.btStack.IsStreamActive() ? 2 : (aclBusy ? 2 : (hidActive ? 4 : 25)));
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LogError("[BT] Excepcion controlada en HciWorkerThreadProc: 0x%08X",
                 static_cast<unsigned>(GetExceptionCode()));
        InterlockedExchange(&g_drv.scanning, 0);
        ShowConsoleNotification(LT(LT_BT_ERROR_GENERIC));
    }
#endif
}

bool UsbBtDriver::Initialize() {
#ifdef _XBOX
    if (InterlockedCompareExchange(&m_initialized, 1, 0) != 0) {
        return true;
    }

    __try {
        // SetAppsDir() se llama antes de Initialize(); memset borraria la ruta
        // y el firmware se buscaria en Hdd1:/Hdd: aunque el plugin viva en otra
        // unidad. Conservarla explicitamente.
        char preservedAppsDir[260];
        _snprintf(preservedAppsDir, sizeof(preservedAppsDir), "%s", g_drv.appsDir);
        preservedAppsDir[sizeof(preservedAppsDir) - 1] = '\0';
        memset(&g_drv, 0, sizeof(g_drv));
        ResetAclTxQueues();
        _snprintf(g_drv.appsDir, sizeof(g_drv.appsDir), "%s", preservedAppsDir);
        g_drv.appsDir[sizeof(g_drv.appsDir) - 1] = '\0';
        g_drv.btStack.Reset();
        g_drv.sbcEncoder.Reset();
        g_drv.btStack.SetAudioQuality(g_preInitAudioQuality);
        g_drv.coldCtrl = g_preInitColdCtrl;
        g_drv.coldPort = g_preInitColdPort;
        InterlockedExchange(&g_drv.coldPortValid,
                            (g_preInitColdCtrl != 0xFFu && g_preInitColdPort != 0xFFu) ? 1 : 0);
        g_drv.audioCapture = m_audioCapture;
        InitializeCriticalSection(&g_drv.lock);
        g_drv.lockInit = true;
        InitializeCriticalSection(&g_drv.aclTxLock);
        g_drv.aclTxLockInit = true;

        // Guard de arranque: si el plugin se carga al encender (tick bajo),
        // retener HCI y cualquier reset USB hasta que el logo de Xbox termine.
        // Una carga manual posterior desde el dashboard no espera.
        const DWORD bootTick = GetTickCount();
        const bool coldBoot = (bootTick < 120000u);
        const bool bootGuardOn = (m_bootGuardEnabled && coldBoot);
        InterlockedExchange(&g_drv.bootGuardEnabled, bootGuardOn ? 1 : 0);
        if (bootGuardOn) {
            DWORD delayMs = static_cast<DWORD>(m_bootGuardSeconds) * 1000u;
            if (delayMs < 8000u)  delayMs = 8000u;
            if (delayMs > 60000u) delayMs = 60000u;
            g_drv.bootGuardUntilMs = bootTick + delayMs;
            LogInfo("[BT-BOOT] Arranque en frio (t=%u ms): Bluetooth retenido %u s "
                    "hasta superar el logo de Xbox.",
                    static_cast<unsigned>(bootTick), static_cast<unsigned>(delayMs / 1000u));
        } else {
            InterlockedExchange(&g_drv.bootGuardReady, 1);
            if (m_bootGuardEnabled) {
                LogInfo("[BT-BOOT] Carga tardia (t=%u ms): guard de arranque omitido.",
                        static_cast<unsigned>(bootTick));
            }
        }
        _snprintf(g_drv.adapterInfo.macStr, sizeof(g_drv.adapterInfo.macStr), "00:00:00:00:00:00");
        _snprintf(g_drv.adapterInfo.hciVersionStr, sizeof(g_drv.adapterInfo.hciVersionStr), "N/A");

        // Validar version de kernel antes de registrar el objeto USBD.
        // ABI estable en los kernels retail conocidos; en builds desconocidos
        // se falla cerrado (no se registra nada) para evitar E71.
        const WORD build = (IsMemoryAddressValid(XboxKrnlVersion) ? XboxKrnlVersion->Build : 0);
        if (!IsSupportedKernelBuild(build)) {
            LogError("[BT] Kernel build %u no verificado; registro USBD omitido por seguridad.",
                     static_cast<unsigned>(build));
            return false;
        }
        if (build != 17559u) {
            LogInfo("[BT] Kernel %u soportado en modo compatible (ABI USBD estable).",
                    static_cast<unsigned>(build));
        }

        g_drv.p_AddDeviceComplete      = reinterpret_cast<UsbdAddDeviceComplete_fn>(ResolveModuleExport("xboxkrnl.exe", ORD_USBD_ADD_DEVICE_COMPLETE));
        g_drv.p_CancelAsyncTransfer    = reinterpret_cast<UsbdCancelAsyncTransfer_fn>(ResolveModuleExport("xboxkrnl.exe", ORD_USBD_CANCEL_ASYNC_TRANSFER));
        g_drv.p_GetDeviceSpeed         = reinterpret_cast<UsbdGetDeviceSpeed_fn>(ResolveModuleExport("xboxkrnl.exe", ORD_USBD_GET_DEVICE_SPEED));
        g_drv.p_GetEndpointDescriptor  = reinterpret_cast<UsbdGetEndpointDescriptor_fn>(ResolveModuleExport("xboxkrnl.exe", ORD_USBD_GET_ENDPOINT_DESCRIPTOR));
        g_drv.p_OpenDefaultEndpoint    = reinterpret_cast<UsbdOpenDefaultEndpoint_fn>(ResolveModuleExport("xboxkrnl.exe", ORD_USBD_OPEN_DEFAULT_ENDPOINT));
        g_drv.p_OpenEndpoint           = reinterpret_cast<UsbdOpenEndpoint_fn>(ResolveModuleExport("xboxkrnl.exe", ORD_USBD_OPEN_ENDPOINT));
        g_drv.p_QueueAsyncTransfer     = reinterpret_cast<UsbdQueueAsyncTransfer_fn>(ResolveModuleExport("xboxkrnl.exe", ORD_USBD_QUEUE_ASYNC_TRANSFER));
        g_drv.p_CloseDefaultEndpoint   = reinterpret_cast<UsbdQueueCloseDefaultEp_fn>(ResolveModuleExport("xboxkrnl.exe", ORD_USBD_QUEUE_CLOSE_DEFAULT_EP));
        g_drv.p_CloseEndpoint          = reinterpret_cast<UsbdQueueCloseEndpoint_fn>(ResolveModuleExport("xboxkrnl.exe", ORD_USBD_QUEUE_CLOSE_ENDPOINT));
        g_drv.p_RemoveDeviceComplete   = reinterpret_cast<UsbdRemoveDeviceComplete_fn>(ResolveModuleExport("xboxkrnl.exe", ORD_USBD_REMOVE_DEVICE_COMPLETE));
        g_drv.p_RegisterDriverObject   = reinterpret_cast<UsbdRegisterDriverObject_fn>(ResolveModuleExport("xboxkrnl.exe", ORD_USBD_REGISTER_DRIVER_OBJECT));
        g_drv.p_UnregisterDriverObject = reinterpret_cast<UsbdUnregisterDriverObject_fn>(ResolveModuleExport("xboxkrnl.exe", ORD_USBD_UNREGISTER_DRIVER_OBJECT));
        g_drv.p_GetDeviceDescriptor    = reinterpret_cast<UsbdGetDeviceDescriptor_fn>(ResolveModuleExport("xboxkrnl.exe", ORD_USBD_GET_DEVICE_DESCRIPTOR));
        g_drv.p_ResetDevice            = reinterpret_cast<UsbdResetDevice_fn>(ResolveModuleExport("xboxkrnl.exe", ORD_USBD_RESET_DEVICE));
        g_drv.p_GetRootHubDeviceNode   = reinterpret_cast<UsbdGetRootHubDeviceNode_fn>(ResolveModuleExport("xboxkrnl.exe", ORD_USBD_GET_ROOT_HUB_DEVICE_NODE));
        g_drv.p_GetPortDeviceNode      = reinterpret_cast<UsbdGetPortDeviceNode_fn>(ResolveModuleExport("xboxkrnl.exe", ORD_USBD_GET_PORT_DEVICE_NODE));

        if (g_drv.p_ResetDevice && IsMemoryAddressValid(reinterpret_cast<void*>(g_drv.p_ResetDevice))) {
            const u32* rstOp = reinterpret_cast<const u32*>(g_drv.p_ResetDevice);
            LogInfo("[BT-COLD] UsbdResetDevice@758=0x%08X op=%08X %08X %08X %08X | RootHub=0x%08X PortNode=0x%08X",
                    reinterpret_cast<unsigned>(g_drv.p_ResetDevice),
                    static_cast<unsigned>(rstOp[0]),
                    static_cast<unsigned>(rstOp[1]),
                    static_cast<unsigned>(rstOp[2]),
                    static_cast<unsigned>(rstOp[3]),
                    reinterpret_cast<unsigned>(g_drv.p_GetRootHubDeviceNode),
                    reinterpret_cast<unsigned>(g_drv.p_GetPortDeviceNode));
        }

        if (!g_drv.p_AddDeviceComplete || !g_drv.p_GetEndpointDescriptor ||
            !g_drv.p_OpenDefaultEndpoint || !g_drv.p_OpenEndpoint ||
            !g_drv.p_QueueAsyncTransfer || !g_drv.p_CloseDefaultEndpoint ||
            !g_drv.p_CloseEndpoint || !g_drv.p_RemoveDeviceComplete ||
            !g_drv.p_RegisterDriverObject || !g_drv.p_UnregisterDriverObject ||
            !g_drv.p_GetDeviceDescriptor) {
            LogError("[BT] No se pudieron resolver todos los exports USBD de xboxkrnl.exe.");
            ShowConsoleNotification(LT(LT_BT_ERROR_GENERIC));
            return false;
        }

        // Configurar objeto de driver USBD en almacenamiento estático
        memset(&g_drv.driverObj, 0, sizeof(g_drv.driverObj));
        // MatchLevel = 2 (Flags 0x00020000): USBD ofrece todas las interfaces,
        // necesario para ver AudioStreaming (01/02) además de la HCI.
        g_drv.driverObj.reserved      = 0x00020000u;
        g_drv.driverObj.AddDevice     = UsbdAddDeviceCb;
        g_drv.driverObj.RemoveDevice  = UsbdRemoveDeviceCb;
        g_drv.driverObj.MatchDevice   = UsbdMatchDeviceCb;
        g_drv.driverObj.optionalEvent = NULL;

        g_drv.pExecModule    = reinterpret_cast<HANDLE*>(ResolveModuleExport("xboxkrnl.exe", 403u));
        g_drv.lastExecModule = (g_drv.pExecModule && IsMemoryAddressValid(g_drv.pExecModule)) ? *g_drv.pExecModule : NULL;

        // Inicializar serializador DPC USBD ANTES de arrancar hilos y sub-modulos
        // (BT worker, HidUsb y UsbAudio comparten este serializador en kernel 17559).
        InitBtUsbdDpcSerializer();

        InterlockedExchange(&g_drv.workerRunning, 1);
        DWORD tid = 0;
        ExCreateThread(
            &g_drv.workerThread,
            0x10000,
            &tid,
            (PVOID)XapiThreadStartup,
            HciWorkerThreadProc,
            this,
            0x02
        );
        if (g_drv.workerThread) {
            XSetThreadProcessor(g_drv.workerThread, 5);
            // El worker alimenta a la vez el A2DP (codificacion SBC + TX coincidente
            // en tiempo real) y el HID. Con prioridad NORMAL, en ABadAvatar/XeUnshackle
            // (mas carga de CPU del hack) se le adelantaban otros hilos y el A2DP se
            // entrecortaba. ABOVE_NORMAL no compite con el kernel pero le da margen.
            SetThreadPriority(g_drv.workerThread, THREAD_PRIORITY_ABOVE_NORMAL);
            ResumeThread(g_drv.workerThread);
        } else {
            InterlockedExchange(&g_drv.workerRunning, 0);
            LogError("[BT] No se pudo crear el hilo trabajador HCI.");
            return false;
        }

        // Resolver punteros del modulo de audio USB (integrado en este driver,
        // sin registrar un segundo USB_DRIVER_OBJECT).
        UsbAudio_Initialize();
        // HID USB en el mismo driver (mando/teclado/raton). Si falla, se ignora:
        // nunca debe impedir que arranque el audio/BT.
        HidUsb_Initialize();

        g_drv.p_RegisterDriverObject(&g_drv.driverObj);
        PromoteDriverToListHead(&g_drv.driverObj);
        InterlockedExchange(&g_drv.driverRegistered, 1);
        EnterCriticalSection(&g_drv.lock);
        g_drv.adapterInfo.driverRegistered = true;
        LeaveCriticalSection(&g_drv.lock);

        LogInfo("[BT] Driver USBD Bluetooth registrado (filtro estricto 0xE0/0x01/0x01, excluye 0x045E y 0x08).");

        // Detección quirúrgica en arranque en frío tras breve asentamiento (500ms).
        // Con guard activo NO se toca el bus: el worker lo hará al liberar el guard.
        if (bootGuardOn) {
            LogInfo("[BT-BOOT] Sondeo/reset USB en frio diferido hasta liberar el guard.");
        } else {
            for (int w = 0; w < 5 && !IsAdapterConnected(); ++w) {
                Sleep(100);
            }
            if (!IsAdapterConnected()) {
                ProbeAndAttachColdBootDongle();
            }
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LogError("[BT] Excepcion al inicializar UsbBtDriver: 0x%08X",
                 static_cast<unsigned>(GetExceptionCode()));
        ShowConsoleNotification(LT(LT_BT_ERROR_GENERIC));
        return false;
    }
#else
    return true;
#endif
}

void UsbBtDriver::Shutdown() {
#ifdef _XBOX
    if (InterlockedCompareExchange(&m_initialized, 0, 0) == 0) {
        return;
    }
    if (InterlockedCompareExchange(&m_shuttingDown, 1, 0) != 0) {
        return;
    }

    __try {
        InterlockedExchange(&g_drv.shuttingDown, 1);
        InterlockedExchange(&g_drv.scanCancelRequested, 1);
        InterlockedExchange(&g_drv.scanning, 0);
        InterlockedExchange(&g_drv.workerRunning, 0);

        DWORD waitRes = WAIT_OBJECT_0;
        if (g_drv.workerThread) {
            waitRes = WaitForSingleObject(g_drv.workerThread, 1500);
            CloseHandle(g_drv.workerThread);
            g_drv.workerThread = NULL;
        }

        g_drv.btStack.SetBleEnabled(false);
        g_drv.btStack.Reset();
        g_drv.btStack.ResetHidState();
        BtHid_Reset();
        ResetAclTxQueues();

        if (g_drv.device != NULL && g_drv.p_CancelAsyncTransfer != NULL) {
            if (InterlockedCompareExchange(&g_drv.ctrlPending, 0, 0) != 0) {
                PostBtUsbdCall(BT_USBD_OP_CANCEL_BT, g_drv.device, &g_drv.ctrlTrb.trb, BT_USBD_TAG_NONE);
            }
            if (g_drv.intrTrb.endpoint != 0) {
                PostBtUsbdCall(BT_USBD_OP_CANCEL_BT, g_drv.device, &g_drv.intrTrb, BT_USBD_TAG_NONE);
            }
            if (g_drv.bulkInHandle != 0) {
                PostBtUsbdCall(BT_USBD_OP_CANCEL_BT, g_drv.device, &g_drv.bulkInTrb, BT_USBD_TAG_NONE);
            }
            if (g_drv.bulkOutHandle != 0) {
                if (InterlockedCompareExchange(&g_drv.bulkOutSlotBusy[0], 0, 0) != 0) {
                    PostBtUsbdCall(BT_USBD_OP_CANCEL_BT, g_drv.device, GetBulkOutTrb(0), BT_USBD_TAG_NONE);
                }
                if (InterlockedCompareExchange(&g_drv.bulkOutSlotBusy[1], 0, 0) != 0) {
                    PostBtUsbdCall(BT_USBD_OP_CANCEL_BT, g_drv.device, GetBulkOutTrb(1), BT_USBD_TAG_NONE);
                }
            }
            for (DWORD sw = 0; sw < 300u &&
                 (InterlockedCompareExchange(&g_drv.ctrlPending, 0, 0) != 0 ||
                  InterlockedCompareExchange(&g_drv.bulkOutPending, 0, 0) != 0); sw += 10u) {
                Sleep(10);
            }
        }

        UsbAudio_Shutdown();
        HidUsb_Shutdown();

        if (InterlockedExchange(&g_drv.driverRegistered, 0) != 0 && g_drv.p_UnregisterDriverObject != NULL) {
            g_drv.p_UnregisterDriverObject(&g_drv.driverObj);
            LogInfo("[BT] Driver USBD desregistrado limpiamente.");
        }

        if (waitRes == WAIT_OBJECT_0) {
            if (g_drv.lockInit) {
                DeleteCriticalSection(&g_drv.lock);
                g_drv.lockInit = false;
            }
            if (g_drv.aclTxLockInit) {
                DeleteCriticalSection(&g_drv.aclTxLock);
                g_drv.aclTxLockInit = false;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        // Nunca propagar excepción durante SafeShutdown()
    }
#endif
}

bool UsbBtDriver::StartBluetoothScan() {
#ifdef _XBOX
    if (InterlockedCompareExchange(&g_drv.scanning, 0, 0) != 0) {
        return false; // Escaneo ya en progreso
    }
    // Si el adaptador aun no esta listo, dejamos la solicitud encolada:
    // el hilo trabajador la ejecutara en cuanto entre en USB_STAGE_READY.
    InterlockedExchange(&g_drv.scanCancelRequested, 0);
    InterlockedExchange(&g_drv.scanRequested, 1);
    return true;
#else
    return false;
#endif
}

void UsbBtDriver::StopBluetoothScan() {
#ifdef _XBOX
    InterlockedExchange(&g_drv.scanCancelRequested, 1);
#endif
}

bool UsbBtDriver::StartConnectDevice(const BtDiscoveredDevice& dev, bool manual) {
#ifdef _XBOX
    if (!IsAdapterReady()) {
        return false;
    }
    EnterCriticalSection(&g_drv.lock);
    g_drv.pendingConnectTarget = dev;
    LeaveCriticalSection(&g_drv.lock);
    InterlockedExchange(&g_drv.pendingConnectManual, manual ? 1 : 0);
    InterlockedExchange(&g_drv.connectRequested, 1);
    return true;
#else
    (void)dev;
    (void)manual;
    return false;
#endif
}

void UsbBtDriver::DisconnectActiveDevice() {
#ifdef _XBOX
    InterlockedExchange(&g_drv.disconnectRequested, 1);
#endif
}

void UsbBtDriver::DisconnectAllControllers() {
#ifdef _XBOX
    InterlockedExchange(&g_drv.disconnectPadsRequested, 1);
#endif
}

void UsbBtDriver::StartTestTone(u32 durationMs) {
#ifdef _XBOX
    if (durationMs > 10000u) durationMs = 10000u;
    g_drv.testTonePhase = 0u;
    u32 rate = static_cast<u32>(g_drv.btStack.GetNegotiatedSampleRate());
    if (rate != 44100u && rate != 48000u) rate = 48000u;
    LONG samples = static_cast<LONG>((durationMs * rate) / 1000u);
    InterlockedExchange(&g_drv.testToneRemainingSamples, samples);
    LogInfo("[BT-A2DP] Tono de prueba 440Hz activado (%u ms, %ld muestras @ %u Hz).",
            static_cast<unsigned>(durationMs), static_cast<long>(samples), static_cast<unsigned>(rate));
#else
    (void)durationMs;
#endif
}

void UsbBtDriver::SetStoredLinkKey(const u8 bdAddr[6], const u8 linkKey[16]) {
#ifdef _XBOX
    if (g_drv.lockInit) {
        EnterCriticalSection(&g_drv.lock);
        g_drv.btStack.SetStoredLinkKey(bdAddr, linkKey);
        LeaveCriticalSection(&g_drv.lock);
    } else {
        g_drv.btStack.SetStoredLinkKey(bdAddr, linkKey);
    }
#else
    (void)bdAddr;
    (void)linkKey;
#endif
}

void UsbBtDriver::ClearStoredLinkKey() {
#ifdef _XBOX
    if (g_drv.lockInit) {
        EnterCriticalSection(&g_drv.lock);
        g_drv.btStack.ClearStoredLinkKey();
        g_drv.btStack.ClearAllSavedDeviceMeta();
        LeaveCriticalSection(&g_drv.lock);
    } else {
        g_drv.btStack.ClearStoredLinkKey();
        g_drv.btStack.ClearAllSavedDeviceMeta();
    }
#endif
}

void UsbBtDriver::ClearStoredLinkKeyFor(const u8 bdAddr[6]) {
#ifdef _XBOX
    if (!bdAddr) return;
    if (g_drv.lockInit) {
        EnterCriticalSection(&g_drv.lock);
        g_drv.btStack.ClearStoredLinkKeyFor(bdAddr);
        LeaveCriticalSection(&g_drv.lock);
    } else {
        g_drv.btStack.ClearStoredLinkKeyFor(bdAddr);
    }
#else
    (void)bdAddr;
#endif
}

void UsbBtDriver::SetSavedDeviceMeta(const u8 bdAddr[6], const char* name, u32 cod, u8 kind) {
#ifdef _XBOX
    if (!bdAddr) return;
    if (g_drv.lockInit) {
        EnterCriticalSection(&g_drv.lock);
        g_drv.btStack.SetSavedDeviceMeta(bdAddr, name, cod, kind);
        LeaveCriticalSection(&g_drv.lock);
    } else {
        g_drv.btStack.SetSavedDeviceMeta(bdAddr, name, cod, kind);
    }
#else
    (void)bdAddr; (void)name; (void)cod; (void)kind;
#endif
}

void UsbBtDriver::ClearSavedDeviceMeta(const u8 bdAddr[6]) {
#ifdef _XBOX
    if (!bdAddr) return;
    if (g_drv.lockInit) {
        EnterCriticalSection(&g_drv.lock);
        g_drv.btStack.ClearSavedDeviceMeta(bdAddr);
        LeaveCriticalSection(&g_drv.lock);
    } else {
        g_drv.btStack.ClearSavedDeviceMeta(bdAddr);
    }
#else
    (void)bdAddr;
#endif
}

void UsbBtDriver::SetAudioProfileMode(int mode) {
#ifdef _XBOX
    LONG m = (mode == 1) ? 1 : 0;
    InterlockedExchange(&g_drv.pendingProfileMode, m);
    if (IsAdapterReady()) {
        InterlockedExchange(&g_drv.profileModeRequested, 1);
    } else {
        g_drv.btStack.SetAudioProfileMode(static_cast<int>(m));
    }
#else
    (void)mode;
#endif
}

int UsbBtDriver::GetAudioProfileMode() const {
#ifdef _XBOX
    return g_drv.btStack.GetAudioProfileMode();
#else
    return 0;
#endif
}

bool UsbBtDriver::IsHfpActive() const {
#ifdef _XBOX
    return g_drv.btStack.IsHfpActive();
#else
    return false;
#endif
}

bool UsbBtDriver::IsScoConnected() const {
#ifdef _XBOX
    return g_drv.btStack.IsScoConnected();
#else
    return false;
#endif
}

u16 UsbBtDriver::GetMicLevel() const {
#ifdef _XBOX
    return g_drv.btStack.GetMicLevel();
#else
    return 0u;
#endif
}

size_t UsbBtDriver::ReadMicPcm16(short* dst, size_t maxSamples) {
#ifdef _XBOX
    return g_drv.btStack.ReadMicPcm16(dst, maxSamples);
#else
    (void)dst;
    (void)maxSamples;
    return 0u;
#endif
}

bool UsbBtDriver::ConsumeNewLinkKey(u8 outBdAddr[6], u8 outLinkKey[16]) {
#ifdef _XBOX
    bool res = false;
    if (g_drv.lockInit) {
        EnterCriticalSection(&g_drv.lock);
        res = g_drv.btStack.ConsumeNewLinkKey(outBdAddr, outLinkKey);
        LeaveCriticalSection(&g_drv.lock);
    } else {
        res = g_drv.btStack.ConsumeNewLinkKey(outBdAddr, outLinkKey);
    }
    return res;
#else
    (void)outBdAddr;
    (void)outLinkKey;
    return false;
#endif
}

int UsbBtDriver::GetConnectionState() const {
#ifdef _XBOX
    return static_cast<int>(g_drv.btStack.GetState());
#else
    return 0;
#endif
}

void UsbBtDriver::GetConnectedTargetMac(char* outMac, int outCap) const {
    if (!outMac || outCap <= 0) return;
    outMac[0] = '\0';
#ifdef _XBOX
    if (g_drv.lockInit) {
        EnterCriticalSection(&g_drv.lock);
        _snprintf(outMac, outCap, "%s", g_drv.btStack.GetTargetMac());
        outMac[outCap - 1] = '\0';
        LeaveCriticalSection(&g_drv.lock);
    }
#endif
}

void UsbBtDriver::SetTestToneEnabled(bool enable) {
#ifdef _XBOX
    if (enable) {
        g_drv.testTonePhase = 0u;
        InterlockedExchange(&g_drv.testToneContinuous, 1);
        InterlockedExchange(&g_drv.testToneRemainingSamples, 0);
        LogInfo("[BT-A2DP] Tono continuo 440Hz activado via IPC.");
    } else {
        InterlockedExchange(&g_drv.testToneContinuous, 0);
        InterlockedExchange(&g_drv.testToneRemainingSamples, 0);
        LogInfo("[BT-A2DP] Tono continuo 440Hz desactivado via IPC.");
    }
#else
    (void)enable;
#endif
}

bool UsbBtDriver::IsTestToneActive() const {
#ifdef _XBOX
    return (InterlockedCompareExchange(&g_drv.testToneContinuous, 0, 0) != 0) ||
           (InterlockedCompareExchange(&g_drv.testToneRemainingSamples, 0, 0) > 0);
#else
    return false;
#endif
}

bool UsbBtDriver::IsStreamActive() const {
#ifdef _XBOX
    return g_drv.btStack.IsStreamActive();
#else
    return false;
#endif
}

void UsbBtDriver::GetConnectedTargetName(char* outName, int outCap) const {
    if (!outName || outCap <= 0) return;
    outName[0] = '\0';
#ifdef _XBOX
    if (g_drv.lockInit) {
        EnterCriticalSection(&g_drv.lock);
        _snprintf(outName, outCap, "%s", g_drv.btStack.GetTargetName());
        outName[outCap - 1] = '\0';
        LeaveCriticalSection(&g_drv.lock);
    }
#endif
}

void UsbBtDriver::GetStreamTelemetry(
    u32& outSent,
    u32& outFailed,
    u32& outSampleRate,
    u32& outBitpool,
    u32& outCredAvail,
    u32& outCredMax
) const {
#ifdef _XBOX
    outSent       = g_drv.a2dpPktsSent;
    outFailed     = g_drv.a2dpPktsFailed;
    outSampleRate = static_cast<u32>(g_drv.btStack.GetNegotiatedSampleRate());
    outBitpool    = static_cast<u32>(g_drv.btStack.GetNegotiatedBitpool());
    outCredAvail  = static_cast<u32>(g_drv.btStack.GetAclCreditsAvailable());
    outCredMax    = static_cast<u32>(g_drv.btStack.GetAclCreditsMax());
#else
    outSent = 0; outFailed = 0; outSampleRate = 0; outBitpool = 0; outCredAvail = 0; outCredMax = 0;
#endif
}

void UsbBtDriver::GetLastError(u32& outUsbdStatus, char* outText, int outCap) const {
    if (outText && outCap > 0) {
        outText[0] = '\0';
    }
#ifdef _XBOX
    outUsbdStatus = static_cast<u32>(InterlockedCompareExchange(&g_drv.lastBulkOutUsbdStatus, 0, 0));
    if (outUsbdStatus == 0u) {
        outUsbdStatus = static_cast<u32>(InterlockedCompareExchange(&g_drv.lastUsbError, 0, 0));
    }
    if (outText && outCap > 0 && g_drv.lockInit) {
        EnterCriticalSection(&g_drv.lock);
        _snprintf(outText, outCap, "%s", g_drv.lastErrorText);
        outText[outCap - 1] = '\0';
        LeaveCriticalSection(&g_drv.lock);
    }
#else
    outUsbdStatus = 0;
#endif
}

bool UsbBtDriver::IsDriverRegistered() const {
#ifdef _XBOX
    return InterlockedCompareExchange(&g_drv.driverRegistered, 0, 0) != 0;
#else
    return false;
#endif
}

bool UsbBtDriver::IsAdapterConnected() const {
#ifdef _XBOX
    return g_drv.device != NULL &&
           InterlockedCompareExchange(&g_drv.removing, 0, 0) == 0 &&
           g_drv.adapterInfo.usbAttached;
#else
    return false;
#endif
}

bool UsbBtDriver::IsAdapterReady() const {
#ifdef _XBOX
    return IsAdapterConnected() &&
           InterlockedCompareExchange(&g_drv.stage, 0, 0) == USB_STAGE_READY &&
           g_drv.adapterInfo.hciReady;
#else
    return false;
#endif
}

bool UsbBtDriver::IsScanning() const {
#ifdef _XBOX
    return InterlockedCompareExchange(&g_drv.scanning, 0, 0) != 0;
#else
    return false;
#endif
}

void UsbBtDriver::GetAdapterInfo(BtAdapterInfo& outInfo) const {
    memset(&outInfo, 0, sizeof(outInfo));
#ifdef _XBOX
    if (g_drv.lockInit) {
        EnterCriticalSection(&g_drv.lock);
        outInfo = g_drv.adapterInfo;
        LeaveCriticalSection(&g_drv.lock);
    } else {
        outInfo = g_drv.adapterInfo;
    }
#endif
}

bool BtDriver_GetLocalBdAddr(u8 outAddr[6]) {
    if (!outAddr) return false;
    u8 tmp[6];
    memset(tmp, 0, sizeof(tmp));
#ifdef _XBOX
    if (g_drv.lockInit) {
        EnterCriticalSection(&g_drv.lock);
        memcpy(tmp, g_drv.adapterInfo.bdAddr, 6);
        LeaveCriticalSection(&g_drv.lock);
    } else {
        memcpy(tmp, g_drv.adapterInfo.bdAddr, 6);
    }
#endif
    bool nonzero = false;
    for (int i = 0; i < 6; ++i) {
        if (tmp[i] != 0u) { nonzero = true; break; }
    }
    if (nonzero) memcpy(outAddr, tmp, 6);
    return nonzero;
}

int UsbBtDriver::GetDiscoveredDevices(BtDiscoveredDevice* outList, int maxCount) const {
    if (!outList || maxCount <= 0) return 0;
#ifdef _XBOX
    int copied = 0;
    if (g_drv.lockInit) {
        EnterCriticalSection(&g_drv.lock);
        int avail = static_cast<int>(InterlockedCompareExchange(&g_drv.discoveredCount, 0, 0));
        copied = (avail < maxCount) ? avail : maxCount;
        if (copied > 0) {
            memcpy(outList, g_drv.discovered, static_cast<size_t>(copied) * sizeof(BtDiscoveredDevice));
        }
        LeaveCriticalSection(&g_drv.lock);
    }
    return copied;
#else
    return 0;
#endif
}

int UsbBtDriver::GetDiscoveredCount() const {
#ifdef _XBOX
    return static_cast<int>(InterlockedCompareExchange(&g_drv.discoveredCount, 0, 0));
#else
    return 0;
#endif
}

bool UsbBtDriver::ConsumeAdapterStateChanged(DetectedBtDevice& outDev) {
#ifdef _XBOX
    if (InterlockedExchange(&g_drv.adapterChangedForUi, 0) == 0) {
        return false;
    }
    BtAdapterInfo info;
    GetAdapterInfo(info);
    memset(&outDev, 0, sizeof(outDev));
    outDev.connected = info.usbAttached;
    outDev.vendorId  = info.vendorId;
    outDev.productId = info.productId;
    outDev.usbPort   = 0;
    outDev.profile   = info.profile;
    return true;
#else
    memset(&outDev, 0, sizeof(outDev));
    return false;
#endif
}

void UsbdDpc_QueueAsync(void* dev, void* trb) {
#ifdef _XBOX
    if (!dev || !trb) return;
    PostBtUsbdCall(BT_USBD_OP_QUEUE_RAW, dev, trb, BT_USBD_TAG_NONE);
#else
    (void)dev; (void)trb;
#endif
}

void UsbdDpc_CancelAsync(void* trb) {
#ifdef _XBOX
    if (!trb) return;
    PostBtUsbdCall(BT_USBD_OP_CANCEL_RAW, NULL, trb, BT_USBD_TAG_NONE);
#else
    (void)trb;
#endif
}

void UsbdDpc_CloseEndpoint(void* dev, void* trb, bool isDefault) {
#ifdef _XBOX
    if (!dev || !trb) return;
    PostBtUsbdCall(isDefault ? BT_USBD_OP_CLOSE_DEFAULT_RAW : BT_USBD_OP_CLOSE_EP_RAW,
                   dev, trb, BT_USBD_TAG_NONE);
#else
    (void)dev; (void)trb; (void)isDefault;
#endif
}

void UsbdDpc_RemoveComplete(void* dev) {
#ifdef _XBOX
    if (!dev) return;
    PostBtUsbdCall(BT_USBD_OP_REMOVE_COMPLETE_RAW, dev, NULL, BT_USBD_TAG_NONE);
#else
    (void)dev;
#endif
}

void UsbdDpc_DrainFromDpc() {
#ifdef _XBOX
    DrainBtUsbdCallsFromDpc();
#endif
}
