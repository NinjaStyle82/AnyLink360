#include "ble_link.h"
#include "logger.h"

#include <stdio.h>
#include <string.h>

static const u16 HCI_OP_LE_SET_SCAN_PARAMS = 0x200Bu;
static const u16 HCI_OP_LE_SET_SCAN_ENABLE = 0x200Cu;
static const u16 HCI_OP_LE_SET_EXT_SCAN_PARAMS = 0x2041u;
static const u16 HCI_OP_LE_SET_EXT_SCAN_ENABLE = 0x2042u;
static const u8  HCI_EVT_LE_META           = 0x3Eu;
static const u8  LE_SUBEVT_ADV_REPORT      = 0x02u;
static const u8  LE_SUBEVT_EXT_ADV_REPORT  = 0x0Du;

static bool (*g_sendHciCmd)(u16, const u8*, u8) = 0;
static BleLinkSendWaitFn g_sendWait = 0;
static volatile bool g_scanning = false;
static bool g_extended = false;

static BleAdvInfo g_found[8];
static int g_foundCount = 0;

void BleLink_SetTransport(bool (*sendHciCmd)(u16, const u8*, u8), BleLinkSendWaitFn sendWait) {
    g_sendHciCmd = sendHciCmd;
    g_sendWait = sendWait;
}

void BleLink_Reset() {
    g_foundCount = 0;
    memset(g_found, 0, sizeof(g_found));
}

static bool HciCmdAccepted(const u8* evt, u16 len) {
    // Command Complete (0x0E) o Command Status (0x0F): status en evt[5].
    if (!evt || len < 6u) return false;
    if (evt[0] != 0x0Eu && evt[0] != 0x0Fu) return false;
    return evt[5] == 0x00u;
}

void BleLink_StartScan() {
    if (!g_sendHciCmd) return;

    // RTL8761BU/UB500: el escaneo legacy caduca a los ~30 s de cargar el
    // firmware. Si el controlador soporta Extended Scan (HCI 5.x) se usa esa
    // ruta; si no, se cae al escaneo legacy de siempre.
    if (g_sendWait) {
        u8 extParams[8] = {
            0x00u,       // own address: public
            0x00u,       // scan filter policy: accept all
            0x01u,       // scanning PHYs: LE 1M
            0x01u,       // active scan
            0x60u, 0x00u,// interval 60 ms
            0x30u, 0x00u // window 30 ms
        };
        u8 evt[64];
        u16 evtLen = 0;
        if (g_sendWait(HCI_OP_LE_SET_EXT_SCAN_PARAMS, extParams, sizeof(extParams),
                       evt, sizeof(evt), &evtLen, 700) && HciCmdAccepted(evt, evtLen)) {
            u8 extEnable[6] = { 0x01u, 0x01u, 0x00u, 0x00u, 0x00u, 0x00u };
            if (g_sendWait(HCI_OP_LE_SET_EXT_SCAN_ENABLE, extEnable, sizeof(extEnable),
                           evt, sizeof(evt), &evtLen, 700) && HciCmdAccepted(evt, evtLen)) {
                g_extended = true;
                g_scanning = true;
                BleLink_Reset();
                LogInfo("[BLE] Escaneo LE extendido activado.");
                return;
            }
        }
    }

    g_extended = false;
    u8 params[7];
    params[0] = 0x01u; // active scan
    params[1] = 0x60u; // interval 60 ms (0x0060 * 0.625)
    params[2] = 0x00u;
    params[3] = 0x30u; // window 30 ms (0x0030)
    params[4] = 0x00u;
    params[5] = 0x00u; // public address
    params[6] = 0x00u; // accept all
    g_sendHciCmd(HCI_OP_LE_SET_SCAN_PARAMS, params, sizeof(params));

    u8 enable[2] = { 0x01u, 0x01u }; // enable, filter duplicates
    g_sendHciCmd(HCI_OP_LE_SET_SCAN_ENABLE, enable, sizeof(enable));
    g_scanning = true;
    BleLink_Reset();
    LogInfo("[BLE] Escaneo LE legacy activado.");
}

void BleLink_StopScan() {
    if (!g_sendHciCmd || !g_scanning) return;
    if (g_extended) {
        u8 enable[6] = { 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u };
        g_sendHciCmd(HCI_OP_LE_SET_EXT_SCAN_ENABLE, enable, sizeof(enable));
        g_extended = false;
    } else {
        u8 enable[2] = { 0x00u, 0x00u };
        g_sendHciCmd(HCI_OP_LE_SET_SCAN_ENABLE, enable, sizeof(enable));
    }
    g_scanning = false;
    LogInfo("[BLE] Escaneo LE detenido.");
}

bool BleLink_IsScanning() {
    return g_scanning;
}

int BleLink_GetFoundCount() {
    return g_foundCount;
}

const BleAdvInfo* BleLink_GetFound(int index) {
    if (index < 0 || index >= g_foundCount) return 0;
    return &g_found[index];
}

static void LogAdv(const BleAdvInfo& a) {
    if (a.hasHidService || (a.hasName && strstr(a.name, "Xbox") != 0)) {
        char mac[18];
        _snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X",
                  a.addr[5], a.addr[4], a.addr[3], a.addr[2], a.addr[1], a.addr[0]);
        LogInfo("[BLE] Adv %s tipo=%u rssi=%d nombre='%s' HID=%u",
                mac, static_cast<unsigned>(a.addrType), static_cast<int>(a.rssi),
                a.hasName ? a.name : "", a.hasHidService ? 1u : 0u);
    }
}

static void UpsertFound(const BleAdvInfo& a) {
    if (g_foundCount >= 8) return;
    int existing = -1;
    for (int i = 0; i < g_foundCount; ++i) {
        if (g_found[i].addrType == a.addrType &&
            memcmp(g_found[i].addr, a.addr, 6) == 0) {
            existing = i;
            break;
        }
    }
    if (existing >= 0) {
        // El nombre suele llegar en el Scan Response, en un anuncio distinto
        // al de la direccion. No pisar un nombre ya conocido con un anuncio
        // sin nombre (el codigo anterior hacia justo eso y se perdia el
        // "Xbox ...").
        BleAdvInfo& cur = g_found[existing];
        const bool newName = a.hasName && a.name[0] != '\0';
        const bool oldName = cur.hasName && cur.name[0] != '\0';
        if (newName && (!oldName || strlen(a.name) > strlen(cur.name))) {
            memcpy(cur.name, a.name, sizeof(cur.name));
            cur.name[sizeof(cur.name) - 1] = '\0';
            cur.hasName = true;
        }
        if (a.hasHidService) cur.hasHidService = true;
        cur.addrType = a.addrType;
        cur.rssi = a.rssi;
    } else {
        g_found[g_foundCount++] = a;
    }
}

bool BleLink_OnHciEvent(const u8* evt, u16 len) {
    if (!evt || len < 4 || evt[0] != HCI_EVT_LE_META) return false;
    const u8 sub = evt[2];
    if (sub != LE_SUBEVT_ADV_REPORT && sub != LE_SUBEVT_EXT_ADV_REPORT) return true;

    const u8 num = evt[3];
    u16 off = 4;
    if (sub == LE_SUBEVT_EXT_ADV_REPORT) {
        // HCI LE Extended Advertising Report (subevent 0x0D):
        // eventType(2), addrType(1), addr(6), primary(1), secondary(1),
        // sid(1), txPower(1), rssi(1), periodic(2), directType(1),
        // directAddr(6), dataLen(1), data...
        for (u8 i = 0; i < num && off + 24u <= len; ++i) {
            const u8* r = evt + off;
            const u8 dataLen = r[23];
            if (off + 24u + dataLen > len) break;
            BleAdvInfo a;
            memset(&a, 0, sizeof(a));
            a.addrType = r[2];
            memcpy(a.addr, r + 3, 6);
            if (Ble_ParseAdvData(r + 24, dataLen, a)) {
                a.rssi = static_cast<signed char>(r[13]);
                UpsertFound(a);
                LogAdv(a);
            }
            off = static_cast<u16>(off + 24u + dataLen);
        }
        return true;
    }

    for (u8 i = 0; i < num && off + 1 < len; ++i) {
        // [eventType][addrType][addr6][dataLen][data...][rssi]
        if (off + 9 > len) break;
        const u8 dataLen = evt[off + 8];
        if (off + 9u + dataLen + 1u > len) break;
        BleAdvInfo a;
        memset(&a, 0, sizeof(a));
        a.addrType = evt[off + 1];
        memcpy(a.addr, evt + off + 2, 6);
        if (Ble_ParseAdvData(evt + off + 9, dataLen, a)) {
            a.rssi = static_cast<signed char>(evt[off + 9 + dataLen]);
            UpsertFound(a);
            LogAdv(a);
        }
        off = static_cast<u16>(off + 9u + dataLen + 1u);
    }
    return true;
}
