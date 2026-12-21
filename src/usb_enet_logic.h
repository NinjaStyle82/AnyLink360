#pragma once

// AnyLink 360 Fase E2 - logica pura de USB Ethernet (sin dependencias de Xbox 360).
// Se comparte entre el plugin (MSVC PPC) y las pruebas host (g++/cl).
// Referencia de protocolo: NetUsb360 / CUsbEnet (GPL-2.0), proferabg y marcusisdahl.

#include <stdint.h>
#include <stddef.h>

struct UsbEnetRxFrame {
    const uint8_t* data;
    uint32_t       length;
    uint32_t       flags;
};

enum UsbEnetHookKind {
    USBENET_HOOK_INVALID = 0,
    USBENET_HOOK_PROLOGUE = 1,
    USBENET_HOOK_THUNK16 = 2,
    USBENET_HOOK_BRANCH4 = 3
};

struct UsbEnetHookEntryInfo {
    int  kind;
    bool chainable16;     // thunk absoluto PowerPC de 16 bytes (se puede encadenar)
    bool branch4;         // b/bl de 4 bytes (fail-closed)
    bool plausiblePrologue;
};

static inline uint32_t UsbEnetLogic_ReadU32LE(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

static inline uint64_t UsbEnetLogic_ReadU64LE(const uint8_t* p) {
    return static_cast<uint64_t>(UsbEnetLogic_ReadU32LE(p)) |
           (static_cast<uint64_t>(UsbEnetLogic_ReadU32LE(p + 4)) << 32);
}

static inline uint16_t UsbEnetLogic_ReadU16LE(const uint8_t* p) {
    return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
}

// Allowlist estricta de adaptadores USB Ethernet soportados.
// bcdDevice se expresa como valor USB normal (0x0100 = rev 1.00).
static inline bool UsbEnetLogic_IsAllowedId(uint16_t vid, uint16_t pid, uint16_t bcdDevice) {
    // Exclusions de seguridad de AnyLink 360: Microsoft no gestionado y clases prohibidas.
    if (vid == 0x045Eu) return false;
    if (vid == 0x0B95u) {
        if (pid == 0x1790u) {
            return bcdDevice >= 0x0100u && bcdDevice <= 0x0400u;
        }
        if (pid == 0x178Au) return true; // AX88178A
        if (pid == 0x1780u) return true; // AX88178 (original devkit)
        return false;
    }
    if (vid == 0x0BDAu && pid == 0x8153u) return true; // RTL8153 / RTL8153B
    if (vid == 0x2357u && pid == 0x0601u) return true; // TP-Link UE300 (RTL8153)
    return false;
}

static inline bool UsbEnetLogic_ShouldClaim(uint16_t vid, uint16_t pid, uint16_t bcdDevice,
                                            uint8_t devClass, uint8_t ifClass, uint8_t ifSubClass) {
    if (!UsbEnetLogic_IsAllowedId(vid, pid, bcdDevice)) return false;
    // Excluir Mass Storage, hubs y Bluetooth tambien a nivel dispositivo.
    if (devClass == 0x08u || devClass == 0x09u || devClass == 0xE0u) return false;
    // Interfaz vendor-specific (FF/FF) del adaptador Ethernet.
    if (ifClass != 0xFFu || ifSubClass != 0xFFu) return false;
    return true;
}

static inline const char* UsbEnetLogic_ChipsetName(uint16_t vid, uint16_t pid, uint16_t bcdDevice) {
    if (vid == 0x0B95u) {
        if (pid == 0x1790u) {
            switch (bcdDevice) {
                case 0x0100u: return "AX88179";
                case 0x0200u: return "AX88179A/B";
                case 0x0300u: return "AX88772D";
                case 0x0400u: return "AX88279";
                default: return "ASIX 1790?";
            }
        }
        if (pid == 0x178Au) return "AX88178A";
        if (pid == 0x1780u) return "AX88178";
    }
    if ((vid == 0x0BDAu && pid == 0x8153u) || (vid == 0x2357u && pid == 0x0601u))
        return "RTL8153/B";
    return "";
}

// AX88179/178A/179A: los frames vienen en un agregado con trailer de 32 bits al final:
//   low16 = numero de descriptores, high16 = offset de la tabla de descriptores.
// Cada descriptor es un DWORD LE: bits 0..15 flags, bits 16..28 longitud del paquete.
// El paquete incluye 2 bytes de prefijo; se devuelve la trama Ethernet (len-2).
static inline bool UsbEnetLogic_ParseAx88179Rx(const uint8_t* buf, uint32_t len,
                                               UsbEnetRxFrame* out, int maxFrames,
                                               int* outCount) {
    if (outCount) *outCount = 0;
    if (!buf || len < 4u || !out || maxFrames <= 0) return false;
    const uint32_t trailerOffset = len - 4u;
    const uint32_t trailer = UsbEnetLogic_ReadU32LE(buf + trailerOffset);
    const uint32_t count = trailer & 0xFFFFu;
    const uint32_t metaOff = trailer >> 16;
    if (count == 0u || metaOff > trailerOffset ||
        count > (trailerOffset - metaOff) / 4u)
        return false;

    uint32_t dataOff = 0u;
    int produced = 0;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t hdrOff = metaOff + i * 4u;
        if (hdrOff + 4u > trailerOffset) return false;
        const uint32_t hdr = UsbEnetLogic_ReadU32LE(buf + hdrOff);
        const uint32_t pktLen = (hdr >> 16) & 0x1FFFu;
        const uint32_t aligned = (pktLen + 7u) & ~7u;
        if (pktLen == 0u) continue;
        if (dataOff + aligned > metaOff) return false;

        const uint8_t* pkt = buf + dataOff;
        dataOff += aligned;

        const uint32_t badFlags = 0x80000000u | 0x40000000u | 0x20000000u; // drop/mii/crc
        if ((hdr & badFlags) != 0u || pktLen < 16u) continue;
        if (produced < maxFrames) {
            out[produced].data = pkt + 2;
            out[produced].length = pktLen - 2u;
            out[produced].flags = hdr;
            ++produced;
        } else {
            return false; // overflow: el llamador debe descartar el lote
        }
    }
    if (outCount) *outCount = produced;
    return true;
}

// RTL8153: registros de 24 bytes (6 DWORD LE), Options1 bits 0..14 = longitud
// (incluye FCS de 4 bytes), seguidos de la trama; alineado a 8 bytes.
static inline bool UsbEnetLogic_ParseRtl8153Rx(const uint8_t* buf, uint32_t len,
                                               UsbEnetRxFrame* out, int maxFrames,
                                               int* outCount) {
    if (outCount) *outCount = 0;
    if (!buf || !out || maxFrames <= 0) return false;
    uint32_t off = 0u;
    int produced = 0;
    while (off < len) {
        if (len - off < 24u) break; // resto de padding final
        const uint8_t* rec = buf + off;
        const uint32_t opts1 = UsbEnetLogic_ReadU32LE(rec);
        const uint32_t pktLen = opts1 & 0x7FFFu;
        if (pktLen == 0u) break;
        const uint32_t recLen = 24u + pktLen;
        const uint32_t aligned = (recLen + 7u) & ~7u;
        if (pktLen <= 4u || pktLen > 1522u + 4u || recLen > (len - off))
            return false;
        if (produced >= maxFrames) return false;
        out[produced].data = rec + 24u;
        out[produced].length = pktLen - 4u;
        out[produced].flags = opts1;
        ++produced;
        off += (aligned <= (len - off)) ? aligned : recLen;
    }
    if (outCount) *outCount = produced;
    return true;
}

// AX88179A/B, AX88772D, AX88279: trailer de 64 bits con contador/offset y
// descriptores de 64 bits (coincide con CAx179AFamily de NetUsb360).
static inline bool UsbEnetLogic_ParseAx179ARx(const uint8_t* buf, uint32_t len,
                                              bool ipAlignment,
                                              UsbEnetRxFrame* out, int maxFrames,
                                              int* outCount) {
    if (outCount) *outCount = 0;
    if (!buf || len < 8u || !out || maxFrames <= 0) return false;
    const uint32_t trailerOffset = len - 8u;
    const uint64_t header = UsbEnetLogic_ReadU64LE(buf + trailerOffset);
    const uint32_t count = static_cast<uint32_t>(header) & 0x1FFFu;
    const uint32_t metaOff = (static_cast<uint32_t>(header) & 0xFFFFE000u) >> 13;
    if (count == 0u || count > trailerOffset / 8u ||
        metaOff != trailerOffset - count * 8u)
        return false;

    const uint32_t prefix = ipAlignment ? 2u : 0u;
    uint32_t dataOff = 0u;
    int produced = 0;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t descOff = metaOff + i * 8u;
        if (descOff + 8u > trailerOffset) return false;
        const uint64_t desc = UsbEnetLogic_ReadU64LE(buf + descOff);
        const uint32_t storedLen = static_cast<uint32_t>(
            (desc & 0x000000007FFF0000ull) >> 16);
        const uint32_t aligned = (storedLen + 7u) & ~7u;
        if (storedLen < prefix || dataOff + aligned > metaOff) return false;
        const uint8_t* pkt = buf + dataOff;
        dataOff += aligned;
        const uint32_t low = static_cast<uint32_t>(desc);
        if ((low & 0x80000000u) != 0u || (low & 0x00000800u) == 0u)
            continue; // drop o rx-ok ausente
        if (produced >= maxFrames) return false;
        out[produced].data = pkt + prefix;
        out[produced].length = storedLen - prefix;
        out[produced].flags = low;
        ++produced;
    }
    if (dataOff != metaOff) return false;
    if (outCount) *outCount = produced;
    return true;
}

// AX88178 original: cabecera de 4 bytes con longitud y complemento.
static inline bool UsbEnetLogic_ParseAx88178Rx(const uint8_t* buf, uint32_t len,
                                               UsbEnetRxFrame* out, int maxFrames,
                                               int* outCount) {
    if (outCount) *outCount = 0;
    if (!buf || !out || maxFrames <= 0) return false;
    uint32_t off = 0u;
    int produced = 0;
    while (off < len) {
        if (len - off < 4u) return false;
        const uint16_t flen = UsbEnetLogic_ReadU16LE(buf + off);
        const uint16_t fcomp = UsbEnetLogic_ReadU16LE(buf + off + 2u);
        if (static_cast<uint16_t>(flen ^ fcomp) != 0xFFFFu) return false;
        const uint32_t aligned = (static_cast<uint32_t>(flen) + 1u) & ~1u;
        if (flen > (len - off - 4u) || aligned > (len - off - 4u)) return false;
        if (produced >= maxFrames) return false;
        out[produced].data = buf + off + 4u;
        out[produced].length = flen;
        out[produced].flags = 0u;
        ++produced;
        off += 4u + aligned;
    }
    if (outCount) *outCount = produced;
    return true;
}

// Decodifica un thunk absoluto PowerPC de 16 bytes:
//   lis rN,hi ; ori/addi/lwz rN,rN/rN,lo ; mtctr rN ; bctr
static inline bool UsbEnetLogic_DecodeThunk16(const uint32_t w[4], uint32_t* outTarget) {
    if (outTarget) *outTarget = 0u;
    if (!w) return false;
    const uint32_t w0 = w[0], w1 = w[1], w2 = w[2], w3 = w[3];
    if ((w0 & 0xFC1F0000u) != 0x3C000000u || w3 != 0x4E800420u) return false;
    const uint32_t reg = (w0 >> 21) & 31u;
    if (w2 != (0x7C0903A6u | (reg << 21))) return false;
    const uint32_t hi = (w0 & 0xFFFFu) << 16;
    const uint32_t pair = (reg << 21) | (reg << 16);
    if ((w1 & 0xFFFF0000u) == (0x60000000u | pair)) {
        if (outTarget) *outTarget = hi | (w1 & 0xFFFFu);
        return true;
    }
    if ((w1 & 0xFFFF0000u) == (0x38000000u | pair)) {
        const int32_t simm = static_cast<int16_t>(w1 & 0xFFFFu);
        if (outTarget) *outTarget = hi + static_cast<uint32_t>(simm);
        return true;
    }
    // lwz rN, lo(rN): no tenemos acceso a memoria aqui; se acepta como thunk
    // encadenable si la forma coincide (el runtime resuelve el slot).
    if ((w1 & 0xFFFF0000u) == (0x80000000u | pair)) {
        if (outTarget) *outTarget = 0u;
        return true;
    }
    return false;
}

// Valida el exito de un thunk de 16 bytes que apunta exactamente a `detour`
// (debe coincidir con WriteJump16 de xbox_hooks.cpp: lis/addi/mtctr/bctr).
static inline bool UsbEnetLogic_IsJump16To(const uint32_t w[4], uint32_t detour) {
    if (!w) return false;
    uint32_t hi = (detour >> 16) & 0xFFFFu;
    if (detour & 0x8000u) hi = (hi + 1u) & 0xFFFFu;
    if (w[0] != (0x3D600000u | hi)) return false;
    if (w[1] != (0x396B0000u | (detour & 0xFFFFu))) return false;
    if (w[2] != 0x7D6903A6u || w[3] != 0x4E800420u) return false;
    return true;
}

// Clasifica el punto de entrada de un hook NIC antes de tocarlo.
// - thunk16: se encadena preservando Stealth/xbdm.
// - branch4 / invalido: fail-closed.
static inline UsbEnetHookEntryInfo UsbEnetLogic_ClassifyHookEntry(const uint32_t w[4]) {
    UsbEnetHookEntryInfo info;
    info.kind = USBENET_HOOK_INVALID;
    info.chainable16 = false;
    info.branch4 = false;
    info.plausiblePrologue = false;
    if (!w) return info;
    if (w[0] == 0u || w[0] == 0xFFFFFFFFu) return info;
    if ((w[0] & 0xFC000000u) == 0x48000000u) {
        info.kind = USBENET_HOOK_BRANCH4;
        info.branch4 = true;
        return info;
    }
    uint32_t target = 0u;
    if (UsbEnetLogic_DecodeThunk16(w, &target)) {
        info.kind = USBENET_HOOK_THUNK16;
        info.chainable16 = true;
        return info;
    }
    if (w[0] == 0x4E800420u || w[0] == 0x4E800020u) return info; // bctr/blr
    if (w[1] == 0u || w[2] == 0u || w[3] == 0u) return info;
    if (w[1] == 0xFFFFFFFFu || w[2] == 0xFFFFFFFFu || w[3] == 0xFFFFFFFFu) return info;
    // Prologo PowerPC plausible (mflr / stwu / stw / std / lis / addi / mr / ori...).
    const uint32_t op = w[0] >> 26;
    if (op == 0u || op == 63u) return info; // opcode 0/63 no son prologos tipicos
    info.kind = USBENET_HOOK_PROLOGUE;
    info.plausiblePrologue = true;
    return info;
}

// Verifica una firma esperada (word & mask) == expected (fail-closed).
static inline bool UsbEnetLogic_VerifyWord(uint32_t word, uint32_t expected, uint32_t mask) {
    return (word & mask) == expected;
}

// Extrae velocidad/duplex del linkState NIC (flags de CNicUser.h).
static inline uint32_t UsbEnetLogic_LinkSpeedMbps(uint32_t linkState) {
    if ((linkState & 0x00000001u) == 0u) return 0u;
    if ((linkState & 0x00000040u) != 0u) return 1000u;
    if ((linkState & 0x00000002u) != 0u) return 100u;
    if ((linkState & 0x00000004u) != 0u) return 10u;
    return 0u;
}

// ---------------------------------------------------------------------------
// Reglas puras de gating de arranque en frio (probadas en tests host).
// El boot guard debe bloquear TODO el trabajo del motor USB Ethernet
// (DriverEntry, AddDevice, chipset, control USB y NicInterfaceFlags) hasta
// superar el logo de Xbox, con un margen y sin competir con los hooks de voz.
// ---------------------------------------------------------------------------
static inline bool UsbEnetLogic_BootGateBlocks(bool bootGuardConfigured, bool bootGuardReady) {
    return !(bootGuardConfigured && bootGuardReady);
}

static inline bool UsbEnetLogic_ColdWorkAllowed(bool bootGuardConfigured,
                                                bool bootGuardReady,
                                                bool coldBoot,
                                                uint32_t readySinceMs,
                                                uint32_t nowMs,
                                                uint32_t guardMarginMs,
                                                bool voiceHooksBusy,
                                                bool voiceDoneKnown,
                                                uint32_t voiceDoneMs,
                                                uint32_t voiceMarginMs) {
    if (UsbEnetLogic_BootGateBlocks(bootGuardConfigured, bootGuardReady)) return false;
    if (voiceHooksBusy) return false;
    if (coldBoot && readySinceMs != 0u &&
        static_cast<int32_t>(nowMs - readySinceMs) < static_cast<int32_t>(guardMarginMs)) {
        return false;
    }
    if (voiceDoneKnown && voiceDoneMs != 0u &&
        static_cast<int32_t>(nowMs - voiceDoneMs) < static_cast<int32_t>(voiceMarginMs)) {
        return false;
    }
    return true;
}

// La interfaz NIC (hooks activos + NicInterfaceFlags) solo se activa cuando el
// boot guard ya se libero, el motor acoplo el nodo y el chipset esta listo.
static inline bool UsbEnetLogic_IsColdScanCandidate(bool descriptorPresent,
                                                    uint16_t vid, uint16_t pid,
                                                    uint16_t bcdDevice, uint8_t devClass,
                                                    uint8_t devSubClass, uint8_t devProtocol) {
    if (!descriptorPresent) return false;
    // Exclusiones universales estrictas: Microsoft, storage, hubs y BT.
    if (vid == 0x045Eu) return false;
    if (devClass == 0x08u || devClass == 0x09u || devClass == 0xE0u) return false;
    // Audio/HID ajenos tampoco son candidatos Ethernet.
    if (devClass == 0x01u || devClass == 0x03u) return false;
    (void)devSubClass;
    (void)devProtocol;
    // Solo adaptadores de la allowlist Ethernet.
    return UsbEnetLogic_IsAllowedId(vid, pid, bcdDevice);
}

// Valida un Configuration Descriptor leido por EP0 en arranque en frio.
// Rechaza cualquier dispositivo que exponga alguna interfaz prohibida
// (Mass Storage 0x08, Hub 0x09, Wireless/BT 0xE0, Audio 0x01 o HID 0x03)
// y exige al menos una interfaz Ethernet valida (Vendor 0xFF o CDC 0x02/0x0A).
static inline bool UsbEnetLogic_ValidateConfigDescriptor(const uint8_t* cfg, uint16_t len) {
    if (!cfg || len < 9u) return false;
    if (cfg[0] < 9u || cfg[1] != 0x02u) return false;
    const uint16_t totalLen = static_cast<uint16_t>(cfg[2] | (static_cast<uint16_t>(cfg[3]) << 8));
    if (totalLen < 9u) return false;
    const uint16_t limit = (totalLen <= len) ? totalLen : len;
    bool hasEnetIf = false;
    uint16_t off = 0u;
    while (off + 2u <= limit) {
        const uint8_t dLen = cfg[off];
        const uint8_t dType = cfg[off + 1u];
        if (dLen < 2u || static_cast<uint32_t>(off) + dLen > limit) break;
        if (dType == 0x04u && dLen >= 9u) {
            const uint8_t ifCls = cfg[off + 5u];
            if (ifCls == 0x08u || ifCls == 0x09u || ifCls == 0xE0u ||
                ifCls == 0x01u || ifCls == 0x03u) {
                return false;
            }
            if (ifCls == 0xFFu || ifCls == 0x02u || ifCls == 0x0Au) {
                hasEnetIf = true;
            }
        }
        off = static_cast<uint16_t>(off + dLen);
    }
    return hasEnetIf;
}

static inline bool UsbEnetLogic_CanActivateInterface(bool bootGuardReleased,
                                                     bool engineAttached,
                                                     bool chipsetReady) {
    return bootGuardReleased && engineAttached && chipsetReady;
}

static const uint32_t USB_ENET_COLD_MAX_ATTEMPTS = 3u; // intento inicial + 2 reintentos
static const uint32_t USB_ENET_COLD_RETRY_MS = 2500u;
static const uint32_t USB_ENET_STAGE0_DIAG_MS = 2000u;

enum UsbEnetColdRetryAction {
    USB_ENET_COLD_RETRY_WAIT = 0,
    USB_ENET_COLD_RETRY_NOW = 1,
    USB_ENET_COLD_RETRY_DONE = 2
};

struct UsbEnetColdRetryPolicy {
    static bool IsExhausted(uint32_t attempts) {
        return attempts >= USB_ENET_COLD_MAX_ATTEMPTS;
    }
    static uint32_t NextRetryAt(uint32_t nowMs) {
        return nowMs + USB_ENET_COLD_RETRY_MS;
    }
    // addDelivered: ya llego Match/Add/Match pendiente -> termina la sonda.
    static int NextAction(bool addDelivered, uint32_t attempts,
                          uint32_t nowMs, uint32_t nextRetryMs) {
        if (addDelivered) return USB_ENET_COLD_RETRY_DONE;
        if (attempts == 0u) return USB_ENET_COLD_RETRY_NOW;
        if (IsExhausted(attempts)) return USB_ENET_COLD_RETRY_DONE;
        if (static_cast<int32_t>(nowMs - nextRetryMs) < 0) return USB_ENET_COLD_RETRY_WAIT;
        return USB_ENET_COLD_RETRY_NOW;
    }
    // Un reintento quirurgico solo puede dirigirse al mismo hub/puerto
    // allowlist ya verificado y con descriptor revalidado en ese instante.
    static bool SameTarget(uint32_t savedHub, uint32_t savedPort,
                           uint32_t hub, uint32_t port) {
        return savedHub == hub && savedPort == port;
    }
    static bool IsPortListed(uint32_t hub, uint32_t port, uint32_t listedHub, uint8_t portMask) {
        return hub != 0u && listedHub == hub && port < 8u && (portMask & (1u << port)) != 0u;
    }
    // Solo se puede seleccionar en [ENET-COLD] un nodo allowlist NO reclamado
    // (DriverObject == NULL). Nunca reofertar ni resetear nodos reclamados.
    static bool CanSelectColdScanNode(bool descriptorCandidate, bool driverObjectNull) {
        return descriptorCandidate && driverObjectNull;
    }
    // Propiedad universal en arranque en frio (kernel 17559):
    // Un adaptador Ethernet bDeviceClass==0x00 (RTL8153, AX88179, UE300, etc.)
    // queda enlazado en USBD a UsbdInterfaceLevelDriverObject en el nodo padre
    // con uno o mas nodos hijos de interfaz sin reclamar (DriverObject == NULL).
    // Solo se permite seleccionar un nodo si:
    //  - paso la verificacion de descriptor HW + config Ethernet, Y
    //  - o bien DriverObject == NULL, o bien DriverObject es el divisor de
    //    interfaces de USBD con >= 1 hijo valido y 0 hijos reclamados.
    // Jamas toca nodos con driver ajeno ni padres con algun hijo reclamado.
    static bool CanSelectColdNodeWithOwnership(bool descriptorCandidate,
                                               bool parentDriverNull,
                                               bool parentIsInterfaceLevelDriver,
                                               uint32_t validChildCount,
                                               uint32_t claimedChildCount) {
        if (!descriptorCandidate) return false;
        if (parentDriverNull) return true;
        if (parentIsInterfaceLevelDriver && validChildCount > 0u && claimedChildCount == 0u) {
            return true;
        }
        return false;
    }
    // Difiere el inicio de [ENET-COLD] mientras BT-COLD/BT-RECOVER/HCI init
    // este activo para evitar contencion durante el arranque, con tope maximo
    // (p. ej. 12 s) para no bloquear nunca a Ethernet si BT tarda o falla.
    static bool ShouldDeferForBt(bool btActive, uint32_t eligibleSinceMs,
                                 uint32_t nowMs, uint32_t maxDeferMs) {
        if (!btActive) return false;
        if (eligibleSinceMs == 0u) return true;
        return static_cast<int32_t>(nowMs - eligibleSinceMs) < static_cast<int32_t>(maxDeferMs);
    }
    static bool CanRetryOnResolvedNode(uint32_t savedHub, uint32_t savedPort,
                                       uint32_t hub, uint32_t port,
                                       bool descriptorValid, uint16_t vid, uint16_t pid,
                                       uint16_t bcdDevice, uint8_t devClass,
                                       uint8_t devSubClass, uint8_t devProtocol,
                                       uint16_t savedVid, uint16_t savedPid) {
        if (!SameTarget(savedHub, savedPort, hub, port)) return false;
        if (!descriptorValid) return false;
        if (vid != savedVid || pid != savedPid) return false;
        return UsbEnetLogic_IsColdScanCandidate(true, vid, pid, bcdDevice,
                                                devClass, devSubClass, devProtocol);
    }
};

// Reglas del alta diferida: el motor se inicializa en el worker pasivo,
// despues de que el callback de USBD publique el nodo y retorne.
struct UsbEnetLifecyclePolicy {
    static uint32_t MatchKey(uint16_t vid, uint16_t pid) {
        return (static_cast<uint32_t>(vid) << 16) | pid;
    }
    static bool AddCallbackQueued(uint32_t pending, uint16_t vid, uint16_t pid) {
        return pending != 0u && pending == MatchKey(vid, pid);
    }
    static bool WorkerReadyForUsbdAdd(bool passive, bool engineInitialized, bool runtimeActive) {
        return passive && engineInitialized && runtimeActive;
    }
    static bool ShouldPrepareAdd(bool enabled, bool removePending) {
        return enabled && !removePending;
    }
    static bool InitAttached(uint32_t initStage, bool deviceAttached) {
        return deviceAttached && initStage > 0u;
    }
    static bool NeedsStage0Diagnostic(uint32_t initStage, uint32_t elapsedMs) {
        return initStage == 0u && elapsedMs >= USB_ENET_STAGE0_DIAG_MS;
    }
    static uint32_t ApplyNicInterfaceFlags(uint32_t originalFlags) {
        return originalFlags | 0x08u; // 0x03 -> 0x0B (bit USB Ethernet)
    }
};

// [ENET-COLD] es una unica pasada pasiva RootHub -> PortNode. Si no hay
// adaptador allowlist, termina sin tocar USB ni repetir resets; jamas existe
// un bucle de resecans globales.
static inline bool UsbEnetLogic_ShouldColdScanOnce(bool bootGuardConfigured,
                                                   bool bootGuardReady,
                                                   bool usbdRegistered,
                                                   bool haveActiveDevice,
                                                   bool addPending,
                                                   bool coldScanDone) {
    if (UsbEnetLogic_BootGateBlocks(bootGuardConfigured, bootGuardReady)) return false;
    if (!usbdRegistered || haveActiveDevice || addPending || coldScanDone) return false;
    return true;
}

// Gate estricto de la sonda pasiva [ENET-COLD]:
//  - boot guard de la variante ya liberado,
//  - margen de 1500 ms tras la liberacion (solo cold boot),
//  - ventana de hooks de voz de AmpJack cerrada (voiceDone) + 2.5 s,
//  - nunca si USBD ya entrego el adaptador Ethernet por MatchDevice/AddDevice.
// La exclusion mutua BT/ENET vive en el unico propietario atomico
// UsbColdOwnerPolicy (NONE/BT/ENET + pausa 1.5 s solo tras reset real).
static inline bool UsbEnetLogic_ColdProbeAllowed(bool bootGuardConfigured,
                                                 bool bootGuardReady,
                                                 bool coldBoot,
                                                 bool guardReleaseKnown,
                                                 uint32_t guardReleaseMs,
                                                 uint32_t nowMs,
                                                 uint32_t guardMarginMs,
                                                 bool voiceDoneKnown,
                                                 uint32_t voiceDoneMs,
                                                 uint32_t voiceMarginMs,
                                                 bool matchOrAddDelivered) {
    if (UsbEnetLogic_BootGateBlocks(bootGuardConfigured, bootGuardReady)) return false;
    if (matchOrAddDelivered) return false;
    if (!voiceDoneKnown) return false;
    if (coldBoot) {
        if (!guardReleaseKnown) return false;
        if (static_cast<int32_t>(nowMs - guardReleaseMs) < static_cast<int32_t>(guardMarginMs)) {
            return false;
        }
    }
    if (static_cast<int32_t>(nowMs - voiceDoneMs) < static_cast<int32_t>(voiceMarginMs)) {
        return false;
    }
    return true;
}
