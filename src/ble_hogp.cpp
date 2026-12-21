#include "ble_hogp.h"
#include "ble_gatt.h"
#include "logger.h"

#include <stdio.h>
#include <string.h>

// ---------------------------------------------------------------------------
// HCI LE / SMP
// ---------------------------------------------------------------------------
static const u16 HCI_OP_DISCONNECT              = 0x0406u;
static const u16 HCI_OP_READ_BD_ADDR            = 0x1009u;
static const u16 HCI_OP_LE_CREATE_CONNECTION    = 0x200Du;
static const u16 HCI_OP_LE_CREATE_CONN_CANCEL   = 0x200Eu;
static const u16 HCI_OP_LE_SET_SCAN_ENABLE      = 0x200Cu;
static const u16 HCI_OP_LE_ENCRYPT              = 0x2017u;
static const u16 HCI_OP_LE_RAND                 = 0x2018u;
static const u16 HCI_OP_LE_START_ENCRYPTION     = 0x2019u;

static const u8  HCI_EVT_DISCONNECTION_COMPLETE = 0x05u;
static const u8  HCI_EVT_ENCRYPTION_CHANGE      = 0x08u;
static const u8  HCI_EVT_COMMAND_COMPLETE       = 0x0Eu;
static const u8  HCI_EVT_COMMAND_STATUS         = 0x0Fu;
static const u8  HCI_EVT_LE_META                = 0x3Eu;

static const u8  LE_SUBEVT_CONN_COMPLETE        = 0x01u;
static const u8  LE_SUBEVT_CONN_UPDATE_COMPLETE = 0x03u;
static const u8  LE_SUBEVT_REMOTE_FEATURES      = 0x04u;
static const u8  LE_SUBEVT_ENH_CONN_COMPLETE    = 0x0Au;

static const u16 L2CAP_CID_ATT = 0x0004u;
static const u16 L2CAP_CID_SMP = 0x0006u;

static const u8 SMP_PAIRING_REQUEST   = 0x01u;
static const u8 SMP_PAIRING_RESPONSE  = 0x02u;
static const u8 SMP_PAIRING_CONFIRM   = 0x03u;
static const u8 SMP_PAIRING_RANDOM    = 0x04u;
static const u8 SMP_PAIRING_FAILED    = 0x05u;
static const u8 SMP_ENCRYPTION_INFO   = 0x06u;
static const u8 SMP_MASTER_ID         = 0x07u;
static const u8 SMP_IDENTITY_INFO     = 0x08u;
static const u8 SMP_IDENTITY_ADDRESS  = 0x09u;
static const u8 SMP_SECURITY_REQUEST  = 0x0Bu;

// XInput: bit Guide. Se mantiene local para no exponer constantes internas.
static const u16 kGuideBit = 0x0400u;

enum BleState {
    BLE_IDLE = 0,
    BLE_CONNECTING,
    BLE_SMP_REQUEST,
    BLE_SMP_CONFIRM,
    BLE_SMP_RANDOM,
    BLE_SMP_ENCRYPT,
    BLE_GATT,
    BLE_READY
};

static BleHogpSendHciCmdFn  g_sendCmd = 0;
static BleHogpSendL2capFn   g_sendL2cap = 0;
static BleHogpSendHciWaitFn g_sendWait = 0;

static BleState g_state = BLE_IDLE;
static u16 g_handle = 0;
static u8  g_peerAddr[6];
static u8  g_peerAddrType = 0;
static u8  g_localAddr[6];

static BleGattClient g_gatt;
static HidPadState g_pad;
static HidDeviceInfo g_bleMap;
static bool g_bleHaveMap = false;
static bool g_steamBle = false;
// Ensamblador HOGP Valve Steam Controller BLE (report ID 0x03, segmentos de 18 B).
static SteamBleState g_steamBleState;
static volatile bool g_padReady = false;
static volatile bool g_guidePending = false;
static u32 g_idleMs = 0;
static u32 g_connectElapsedMs = 0;
static u32 g_reports = 0;
static char g_peerName[64] = "";

// Reensamblado L2CAP de la conexion LE (un solo enlace BLE).
static u8  g_rxBuf[512];
static u16 g_rxLen = 0;
static u16 g_rxExpected = 0;
static bool g_rxActive = false;

// SMP (legacy Just Works, con bonding opcional).
static u8  g_preq[7];
static u8  g_pres[7];
static u8  g_localRand[16];
static u8  g_peerRand[16];
static u8  g_peerConfirm[16];
static u8  g_stk[16];
static bool g_gotPeerConfirm = false;

// Distribucion de claves SMP (fase 3). GATT arranca cuando ambos lados acaban.
static bool g_pairing = false;      // emparejamiento nuevo, no reconnect con LTK
static bool g_encrypted = false;
static u16  g_keysReceived = 0;     // bit n = codigo SMP n recibido
static u8   g_nextKeyToSend = 0;
static u32  g_keyWaitMs = 0;

// Bonding (LTK distribuida por el mando). Se conserva solo en RAM; sirve
// para reconectar sin re-emparejar durante la misma sesion de consola.
static bool g_haveLtk = false;
static u8   g_ltk[16];
static u8   g_ltkRand[8];
static u16  g_ltkEdiv = 0;

static u16 g_lastRumbleLeft = 0xFFFFu;
static u16 g_lastRumbleRight = 0xFFFFu;
static u32 g_suppressReconnectMs = 0;

static void PutLe16(u8* p, u16 v) {
    p[0] = static_cast<u8>(v & 0xFFu);
    p[1] = static_cast<u8>((v >> 8) & 0xFFu);
}

static void SendAtt(const u8* pdu, u16 len) {
    if (g_sendL2cap && g_handle && pdu && len) {
        g_sendL2cap(g_handle, L2CAP_CID_ATT, pdu, len);
    }
}

static void SendSmp(const u8* pdu, u16 len) {
    if (g_sendL2cap && g_handle && pdu && len) {
        g_sendL2cap(g_handle, L2CAP_CID_SMP, pdu, len);
    }
}

static void SendSmpCode(u8 code, u8 reason) {
    u8 pdu[2] = { code, reason };
    SendSmp(pdu, 2);
}

// AES-128 en el propio controlador (HCI_LE_Encrypt). Los arrays van en el
// mismo orden little-endian que se transmite por el aire.
static bool Aes128(const u8 key[16], const u8 plain[16], u8 out[16]) {
    if (!g_sendWait) return false;
    u8 params[32];
    memcpy(params, key, 16);
    memcpy(params + 16, plain, 16);
    u8 evt[64];
    u16 evtLen = 0;
    if (!g_sendWait(HCI_OP_LE_ENCRYPT, params, 32, evt, sizeof(evt), &evtLen, 3000)) {
        return false;
    }
    // Command Complete: [0]=0x0E [1]=len [2]=ncmd [3..4]=opcode [5]=status
    if (evtLen < 22u || evt[0] != HCI_EVT_COMMAND_COMPLETE || evt[5] != 0x00u) {
        return false;
    }
    memcpy(out, &evt[6], 16);
    return true;
}

static bool LeRand16(u8 out[16]) {
    if (!g_sendWait) return false;
    for (int half = 0; half < 2; ++half) {
        u8 evt[32];
        u16 evtLen = 0;
        if (!g_sendWait(HCI_OP_LE_RAND, 0, 0, evt, sizeof(evt), &evtLen, 3000)) return false;
        if (evtLen < 14u || evt[0] != HCI_EVT_COMMAND_COMPLETE || evt[5] != 0x00u) return false;
        memcpy(out + half * 8, &evt[6], 8);
    }
    return true;
}

// c1 = e(k, e(k, r XOR p1) XOR p2), con TK=0 en Just Works.
static bool BuildConfirm(const u8 random[16], u8 out[16]) {
    u8 p1[16];
    u8 p2[16];
    u8 k[16];
    u8 t[16];
    u8 e1[16];

    // La spec escribe p1/p2 MSB primero; estos buffers son little-endian,
    // asi que los campos van en orden inverso.
    // p1 = pres || preq || rat || iat (iat = direccion publica local)
    p1[0] = 0x00u;
    p1[1] = g_peerAddrType;
    memcpy(p1 + 2, g_preq, 7);
    memcpy(p1 + 9, g_pres, 7);

    // p2 = padding(4) || ia || ra
    memset(p2, 0, sizeof(p2));
    memcpy(p2, g_peerAddr, 6);
    memcpy(p2 + 6, g_localAddr, 6);

    memset(k, 0, sizeof(k));
    for (int i = 0; i < 16; ++i) t[i] = static_cast<u8>(random[i] ^ p1[i]);
    if (!Aes128(k, t, e1)) return false;
    for (int i = 0; i < 16; ++i) t[i] = static_cast<u8>(e1[i] ^ p2[i]);
    return Aes128(k, t, out);
}

// STK = s1(TK, Srand, Mrand) = e(TK, Srand[0..7] || Mrand[0..7]), MSB first:
// en little-endian Mrand va primero.
static bool BuildStk() {
    u8 k[16];
    u8 t[16];
    memset(k, 0, sizeof(k));
    memcpy(t, g_localRand, 8);
    memcpy(t + 8, g_peerRand, 8);
    return Aes128(k, t, g_stk);
}

static void StartEncryption() {
    if (!g_sendCmd || !g_handle) return;
    u8 params[28];
    memset(params, 0, sizeof(params));
    PutLe16(params, g_handle);

    const u8* key = g_stk;
    if (g_haveLtk) {
        memcpy(params + 2, g_ltkRand, 8);
        PutLe16(params + 10, g_ltkEdiv);
        key = g_ltk;
    }
    memcpy(params + 12, key, 16);

    g_sendCmd(HCI_OP_LE_START_ENCRYPTION, params, sizeof(params));
    g_state = BLE_SMP_ENCRYPT;
    LogInfo("[BLE-SMP] LE_Start_Encryption handle=0x%04X (%s).",
            static_cast<unsigned>(g_handle), g_haveLtk ? "LTK guardada" : "STK Just Works");
}

static void GattReportCb(const u8* report, u16 len);

static void GattMapCb(const u8* map, u16 len) {
    if (!map || len < 6u) return;
    HidDeviceInfo info;
    memset(&info, 0, sizeof(info));
    if (Hid_ParseReportDescriptor(map, len, info)) {
        info.kind = HID_KIND_GAMEPAD;
        info.family = HID_FAMILY_GENERIC;
        info.protocol = HID_PROTO_GENERIC;
        g_bleMap = info;
        g_bleHaveMap = true;
        LogInfo("[BLE-HOGP] Report Map OK: fields=%u reportIds=%u.",
                static_cast<unsigned>(info.fieldCount),
                static_cast<unsigned>(info.hasReportIds));
    } else {
        LogInfo("[BLE-HOGP] Report Map no interpretable (%u bytes); se usan decodificadores fijos.",
                static_cast<unsigned>(len));
    }
}

static void StartGatt() {
    g_gatt.Reset();
    g_gatt.SetCallbacks(SendAtt, GattMapCb, GattReportCb);
    g_gatt.Start();
    g_state = BLE_GATT;
    LogInfo("[BLE-HOGP] Enlace cifrado; descubriendo HID/GATT.");
}

static void GattReportCb(const u8* report, u16 len) {
    if (!report || len == 0u) return;

    if (g_steamBle) {
        HidPadState st;
        memset(&st, 0, sizeof(st));
        if (!SteamBle_HandleReport(g_steamBleState, report, len, st) || !st.valid) return;
        if ((st.buttons & kGuideBit) != 0u && (g_pad.buttons & kGuideBit) == 0u) {
            g_guidePending = true;
        }
        g_pad = st;
        g_padReady = true;
        g_idleMs = 0;
        ++g_reports;
        return;
    }

    HidPadState st;
    memset(&st, 0, sizeof(st));
    bool ok = false;
    // Las notificaciones HOGP no llevan Report ID: 16 bytes son el reporte
    // Xbox puro aunque su primer byte (eje X) sea 0x01.
    if (len == 16u) {
        ok = DecodeXboxBt(report, len, st);
    } else if (len > 16u && report[0] == 0x01u) {
        ok = DecodeXboxBt(report + 1, static_cast<u16>(len - 1u), st);
    }
    if (!ok && g_bleHaveMap) {
        HidPadState mapped;
        memset(&mapped, 0, sizeof(mapped));
        if (Hid_DecodeGamepad(g_bleMap, report, len, mapped)) {
            st = mapped;
            ok = true;
        }
    }
    // Respaldo Flydigi Vader/Apex BLE (reporte 0x01 de 15 bytes). El mapa HID
    // ya decodifica los botones estandar cuando esta disponible; esto cubre
    // mandos cuyo Report Map no se pudo leer y el Home de byte 12.
    if (!ok && len >= 13u && report[0] == 0x01u) {
        HidPadState fg;
        memset(&fg, 0, sizeof(fg));
        if (DecodeFlydigiBle(report, len, fg)) {
            st = fg;
            ok = true;
        }
    }
    if (!ok) {
        ok = DecodeXboxBt(report, len, st);
    }
    if (!ok) return;

    // El descriptor/decodificador de Flydigi no siempre expone Home. El
    // reporte Bluetooth DInput de 15 bytes lo lleva en byte 12 (0x80).
    if (len >= 13u && len < 16u && report[0] == 0x01u) {
        if ((report[12] & 0x80u) != 0u) {
            st.buttons |= HID_PAD_GUIDE_BIT;
            st.rawButtons |= HID_RAW_HOME_BIT;
        } else {
            st.buttons = static_cast<u16>(st.buttons & ~HID_PAD_GUIDE_BIT);
            st.rawButtons &= ~HID_RAW_HOME_BIT;
        }
    }
    st.valid = 1u;
    if ((st.buttons & kGuideBit) != 0u && (g_pad.buttons & kGuideBit) == 0u) {
        g_guidePending = true;
    }
    g_pad = st;
    g_padReady = true;
    g_idleMs = 0;
    ++g_reports;
}

// Claves que pedimos en Pairing Request y el peer acepto enviar.
static bool AllPeerKeysReceived() {
    u16 need = 0;
    if (g_pres[6] & 0x01u) need |= (1u << SMP_ENCRYPTION_INFO) | (1u << SMP_MASTER_ID);
    if (g_pres[6] & 0x02u) need |= (1u << SMP_IDENTITY_INFO) | (1u << SMP_IDENTITY_ADDRESS);
    return (g_keysReceived & need) == need;
}

// Se ejecuta en Tick y envia una clave por llamada para no agotar creditos ACL.
// El mando sigue parpadeando y no manda input si no intercambiamos nuestras claves.
static void ContinueKeyDistribution(u32 elapsedMs) {
    if (!g_pairing || !g_encrypted) return;
    g_keyWaitMs += elapsedMs;
    if (!AllPeerKeysReceived() && g_keyWaitMs < 2000u) return;

    while (g_nextKeyToSend < 4u) {
        const u8 code = static_cast<u8>(SMP_ENCRYPTION_INFO + g_nextKeyToSend++);
        const u8 group = (code <= SMP_MASTER_ID) ? 0x01u : 0x02u; // EncKey : IdKey
        if ((g_pres[5] & group) == 0u) continue;

        u8 pdu[17];
        memset(pdu, 0, sizeof(pdu));
        if (code != SMP_IDENTITY_ADDRESS && !LeRand16(pdu + 1)) {
            LogError("[BLE-SMP] LE_Rand fallo.");
        }
        pdu[0] = code;
        u16 pduLen = 17u;                                  // LTK / IRK
        if (code == SMP_MASTER_ID) pduLen = 11u;           // EDIV + Rand
        if (code == SMP_IDENTITY_ADDRESS) {
            pdu[1] = 0x00u;                                // public address
            memcpy(pdu + 2, g_localAddr, 6);
            pduLen = 8u;
        }
        SendSmp(pdu, pduLen);
        return;
    }
    g_pairing = false;
    StartGatt();
}

static void SendPairingRequest() {
    g_pairing = true;
    g_encrypted = false;
    g_keysReceived = 0;
    g_nextKeyToSend = 0;
    g_keyWaitMs = 0;
    g_preq[0] = SMP_PAIRING_REQUEST;
    g_preq[1] = 0x03u; // NoInputNoOutput -> Just Works
    g_preq[2] = 0x00u; // OOB no disponible
    g_preq[3] = 0x01u; // bonding, sin MITM, sin Secure Connections (legacy)
    g_preq[4] = 16u;   // tamano maximo de clave
    g_preq[5] = 0x03u; // nosotros distribuimos EncKey + IdKey
    g_preq[6] = 0x03u; // el mando distribuye EncKey + IdKey
    SendSmp(g_preq, sizeof(g_preq));
    g_state = BLE_SMP_REQUEST;
    LogInfo("[BLE-SMP] Pairing Request Just Works (legacy, bonding).");
}

static void HandleSmp(const u8* pdu, u16 len) {
    if (!pdu || len < 1u) return;
    const u8 code = pdu[0];
    if (code < 0x10u) g_keysReceived |= static_cast<u16>(1u << code);

    if (code == SMP_SECURITY_REQUEST) {
        // El mando pide seguridad; ya somos nosotros quienes iniciamos el
        // pairing justo tras conectar.
        return;
    }

    if (code == SMP_PAIRING_RESPONSE && len >= 7u) {
        memcpy(g_pres, pdu, 7);
        if (!LeRand16(g_localRand)) {
            LogError("[BLE-SMP] LE_Rand fallo.");
            SendSmpCode(SMP_PAIRING_FAILED, 0x03u);
            return;
        }
        u8 confirm[16];
        if (!BuildConfirm(g_localRand, confirm)) {
            LogError("[BLE-SMP] AES/confirm fallo.");
            SendSmpCode(SMP_PAIRING_FAILED, 0x03u);
            return;
        }
        u8 out[17];
        out[0] = SMP_PAIRING_CONFIRM;
        memcpy(out + 1, confirm, 16);
        SendSmp(out, sizeof(out));
        g_state = BLE_SMP_CONFIRM;
    } else if (code == SMP_PAIRING_CONFIRM && len >= 17u) {
        memcpy(g_peerConfirm, pdu + 1, 16);
        g_gotPeerConfirm = true;
        // Como iniciador, tras el confirm del mando enviamos nuestro random.
        u8 out[17];
        out[0] = SMP_PAIRING_RANDOM;
        memcpy(out + 1, g_localRand, 16);
        SendSmp(out, sizeof(out));
        g_state = BLE_SMP_RANDOM;
    } else if (code == SMP_PAIRING_RANDOM && len >= 17u) {
        if (!g_gotPeerConfirm) {
            SendSmpCode(SMP_PAIRING_FAILED, 0x03u);
            return;
        }
        memcpy(g_peerRand, pdu + 1, 16);
        if (!BuildStk()) {
            SendSmpCode(SMP_PAIRING_FAILED, 0x03u);
            return;
        }
        StartEncryption();
    } else if (code == SMP_ENCRYPTION_INFO && len >= 17u) {
        memcpy(g_ltk, pdu + 1, 16);
        g_haveLtk = true;
    } else if (code == SMP_MASTER_ID && len >= 11u) {
        g_ltkEdiv = static_cast<u16>(pdu[1] | (static_cast<u16>(pdu[2]) << 8));
        memcpy(g_ltkRand, pdu + 3, 8);
    } else if (code == SMP_PAIRING_FAILED && len >= 2u) {
        LogError("[BLE-SMP] Pairing failed reason=0x%02X.", static_cast<unsigned>(pdu[1]));
        if (g_handle != 0u) {
            u8 disc[3];
            PutLe16(disc, g_handle);
            disc[2] = 0x05u;
            g_sendCmd(HCI_OP_DISCONNECT, disc, sizeof(disc));
        }
        BleHogp_Reset();
    }
}

void BleHogp_SetTransport(BleHogpSendHciCmdFn sendCmd,
                          BleHogpSendL2capFn sendL2cap,
                          BleHogpSendHciWaitFn sendWait) {
    g_sendCmd = sendCmd;
    g_sendL2cap = sendL2cap;
    g_sendWait = sendWait;
}

void BleHogp_SetLocalAddress(const u8 addr[6]) {
    if (addr) memcpy(g_localAddr, addr, 6);
}

void BleHogp_Reset() {
    g_state = BLE_IDLE;
    g_handle = 0;
    g_rxLen = 0;
    g_rxExpected = 0;
    g_rxActive = false;
    g_padReady = false;
    g_guidePending = false;
    g_steamBle = false;
    memset(&g_steamBleState, 0, sizeof(g_steamBleState));
    g_gotPeerConfirm = false;
    g_pairing = false;
    g_encrypted = false;
    g_keysReceived = 0;
    g_nextKeyToSend = 0;
    g_keyWaitMs = 0;
    g_idleMs = 0;
    g_lastRumbleLeft = 0xFFFFu;
    g_lastRumbleRight = 0xFFFFu;
    memset(&g_pad, 0, sizeof(g_pad));
    memset(g_stk, 0, sizeof(g_stk));
    memset(g_peerRand, 0, sizeof(g_peerRand));
    memset(g_peerConfirm, 0, sizeof(g_peerConfirm));
    g_gatt.Reset();
    g_bleHaveMap = false;
    memset(&g_bleMap, 0, sizeof(g_bleMap));
}

bool BleHogp_StartConnect(const u8 addr[6], u8 addrType, bool isSteam, const char* peerName) {
    if (!g_sendCmd || !addr || g_state != BLE_IDLE) return false;

    const bool samePeer = (memcmp(addr, g_peerAddr, 6) == 0);
    if (!samePeer) {
        g_haveLtk = false;
        memset(g_ltk, 0, sizeof(g_ltk));
        memset(g_ltkRand, 0, sizeof(g_ltkRand));
        g_ltkEdiv = 0;
    }

    BleHogp_Reset();
    g_steamBle = isSteam;
    g_connectElapsedMs = 0u;
    g_reports = 0u;
    if (peerName && peerName[0] != '\0') {
        _snprintf(g_peerName, sizeof(g_peerName) - 1u, "%s", peerName);
        g_peerName[sizeof(g_peerName) - 1u] = '\0';
    } else {
        _snprintf(g_peerName, sizeof(g_peerName) - 1u, "%s",
                  isSteam ? "Steam Controller (BLE)" : "Xbox Wireless Controller (BLE)");
        g_peerName[sizeof(g_peerName) - 1u] = '\0';
    }
    // Reservar el estado antes de cualquier comando sincrono: el puente
    // HCI puede bombear eventos y re-entrar en el escaneo.
    g_state = BLE_CONNECTING;

    // Necesitamos la direccion publica local para c1 (SMP).
    bool localZero = true;
    for (int i = 0; i < 6; ++i) {
        if (g_localAddr[i] != 0u) { localZero = false; break; }
    }
    if (localZero && g_sendWait) {
        u8 evt[32];
        u16 evtLen = 0;
        if (g_sendWait(HCI_OP_READ_BD_ADDR, 0, 0, evt, sizeof(evt), &evtLen, 2000) &&
            evtLen >= 12u && evt[0] == HCI_EVT_COMMAND_COMPLETE && evt[5] == 0x00u) {
            memcpy(g_localAddr, &evt[6], 6);
            LogInfo("[BLE-HOGP] Direccion local %02X:%02X:%02X:%02X:%02X:%02X.",
                    g_localAddr[5], g_localAddr[4], g_localAddr[3],
                    g_localAddr[2], g_localAddr[1], g_localAddr[0]);
        }
    }

    // Asegurar que el escaneo LE esta detenido antes de crear la conexion.
    if (g_sendWait) {
        const u8 scanOff[2] = { 0x00u, 0x00u };
        u8 evt[32];
        u16 evtLen = 0;
        g_sendWait(HCI_OP_LE_SET_SCAN_ENABLE, scanOff, 2, evt, sizeof(evt), &evtLen, 1200);
    }

    memcpy(g_peerAddr, addr, 6);
    g_peerAddrType = addrType;
    u8 params[25];
    memset(params, 0, sizeof(params));
    PutLe16(params + 0, 0x0060u); // scan interval 60 ms
    PutLe16(params + 2, 0x0030u); // scan window 30 ms
    params[4] = 0x00u;            // filtro: direccion explicita
    params[5] = addrType;
    memcpy(params + 6, addr, 6);
    params[12] = 0x00u;           // direccion propia publica
    PutLe16(params + 13, 0x0006u); // conn interval min 7.5 ms
    PutLe16(params + 15, 0x000Cu); // conn interval max 15 ms
    PutLe16(params + 17, 0x0000u); // latency 0
    PutLe16(params + 19, 0x0190u); // supervision timeout 5 s
    PutLe16(params + 21, 0x0000u); // min CE length
    PutLe16(params + 23, 0x0000u); // max CE length

    if (!g_sendCmd(HCI_OP_LE_CREATE_CONNECTION, params, sizeof(params))) {
        LogError("[BLE-HOGP] LE_Create_Connection fallo.");
        BleHogp_Reset();
        return false;
    }

    g_state = BLE_CONNECTING;
    LogInfo("[BLE-HOGP] Creando conexion LE con %02X:%02X:%02X:%02X:%02X:%02X (type=%u).",
            addr[5], addr[4], addr[3], addr[2], addr[1], addr[0],
            static_cast<unsigned>(addrType));
    return true;
}

bool BleHogp_IsConnecting() {
    return g_state != BLE_IDLE && g_state != BLE_READY;
}

bool BleHogp_IsConnected() {
    return g_handle != 0u && g_state != BLE_IDLE && g_state != BLE_CONNECTING;
}

bool BleHogp_IsHandle(u16 handle) {
    return g_handle != 0u && handle == g_handle;
}

bool BleHogp_GetConnectedMac(char outMac[18]) {
    if (!outMac) return false;
    outMac[0] = '\0';
    if (!BleHogp_IsConnected() && !BleHogp_IsPadReady()) return false;
    _snprintf(outMac, 18, "%02X:%02X:%02X:%02X:%02X:%02X",
              static_cast<unsigned>(g_peerAddr[5]),
              static_cast<unsigned>(g_peerAddr[4]),
              static_cast<unsigned>(g_peerAddr[3]),
              static_cast<unsigned>(g_peerAddr[2]),
              static_cast<unsigned>(g_peerAddr[1]),
              static_cast<unsigned>(g_peerAddr[0]));
    outMac[17] = '\0';
    return true;
}

bool BleHogp_GetDisplayName(char outName[64]) {
    if (!outName) return false;
    outName[0] = '\0';
    if (!BleHogp_IsConnected() && !BleHogp_IsPadReady()) return false;
    _snprintf(outName, 64, "%s",
              g_peerName[0] ? g_peerName : (g_steamBle ? "Steam Controller (BLE)" : "Xbox Wireless Controller (BLE)"));
    outName[63] = '\0';
    return true;
}

u32 BleHogp_GetReportCount() {
    return g_reports;
}

static void HandleConnectionComplete(const u8* evt, u16 len, bool enhanced) {
    const u8 status = evt[3];
    const u16 handle = static_cast<u16>((static_cast<u16>(evt[4]) |
                        (static_cast<u16>(evt[5]) << 8)) & 0x0FFFu);
    if (status != 0x00u || handle == 0u) {
        LogError("[BLE-HOGP] Connection Complete fallo status=0x%02X.", static_cast<unsigned>(status));
        g_state = BLE_IDLE;
        g_handle = 0;
        return;
    }

    const u8 peerType = evt[7];
    const u8* peerAddr = evt + 8;
    const bool samePeer = (memcmp(peerAddr, g_peerAddr, 6) == 0);
    if (!samePeer && g_state != BLE_CONNECTING) {
        return;
    }

    memcpy(g_peerAddr, peerAddr, 6);
    g_peerAddrType = peerType;
    g_handle = handle;
    g_rxLen = 0;
    g_rxExpected = 0;
    g_rxActive = false;
    g_gotPeerConfirm = false;
    g_padReady = false;

    LogInfo("[BLE-HOGP] Conexion LE OK handle=0x%04X role=%u enhanced=%u.",
            static_cast<unsigned>(g_handle), static_cast<unsigned>(evt[6]), enhanced ? 1u : 0u);

    // Si tenemos LTK de esta misma sesion, reintentar cifrado directo;
    // si el mando ya no la acepta, Pairing Failed/PIN missing forzara
    // una nueva conexion limpia.
    if (g_haveLtk) {
        StartEncryption();
    } else {
        SendPairingRequest();
    }
}

bool BleHogp_OnHciEvent(const u8* evt, u16 len) {
    if (!evt || len < 3u) return false;
    const u8 code = evt[0];

    if (code == HCI_EVT_DISCONNECTION_COMPLETE && len >= 6u) {
        const u16 handle = static_cast<u16>((static_cast<u16>(evt[3]) |
                            (static_cast<u16>(evt[4]) << 8)) & 0x0FFFu);
        if (handle == g_handle && g_handle != 0u) {
            LogInfo("[BLE-HOGP] Mando LE desconectado handle=0x%04X reason=0x%02X.",
                    static_cast<unsigned>(g_handle), static_cast<unsigned>(evt[5]));
            BleHogp_Reset();
            return true;
        }
        return false;
    }

    if (code == HCI_EVT_ENCRYPTION_CHANGE && len >= 6u) {
        const u16 handle = static_cast<u16>((static_cast<u16>(evt[3]) |
                            (static_cast<u16>(evt[4]) << 8)) & 0x0FFFu);
        if (handle != g_handle || g_handle == 0u) return false;

        if (evt[2] == 0x00u && evt[5] != 0x00u) {
            LogInfo("[BLE-HOGP] Enlace cifrado (handle=0x%04X).", static_cast<unsigned>(handle));
            g_encrypted = true;
            if (!g_pairing) StartGatt(); // si emparejamos, ContinueKeyDistribution lo hace
        } else {
            LogError("[BLE-HOGP] Encryption Change fallo status=0x%02X enc=%u.",
                     static_cast<unsigned>(evt[2]), static_cast<unsigned>(evt[5]));
            if (g_haveLtk) {
                // La LTK ya no vale para este mando: re-emparejar en la
                // siguiente conexion.
                g_haveLtk = false;
                memset(g_ltk, 0, sizeof(g_ltk));
                memset(g_ltkRand, 0, sizeof(g_ltkRand));
                g_ltkEdiv = 0;
            }
            u8 disc[3];
            PutLe16(disc, g_handle);
            disc[2] = 0x05u; // authentication failure
            g_sendCmd(HCI_OP_DISCONNECT, disc, sizeof(disc));
            BleHogp_Reset();
        }
        return true;
    }

    if (code == HCI_EVT_COMMAND_COMPLETE && len >= 6u) {
        const u16 opcode = static_cast<u16>(static_cast<u16>(evt[3]) |
                          (static_cast<u16>(evt[4]) << 8));
        if (opcode == HCI_OP_LE_CREATE_CONNECTION && g_state == BLE_CONNECTING) {
            if (evt[5] != 0x00u) {
                LogError("[BLE-HOGP] LE_Create_Connection status=0x%02X.", static_cast<unsigned>(evt[5]));
                BleHogp_Reset();
            }
            return true;
        }
        if (opcode == HCI_OP_LE_START_ENCRYPTION) {
            if (evt[5] != 0x00u) {
                LogError("[BLE-HOGP] LE_Start_Encryption status=0x%02X.", static_cast<unsigned>(evt[5]));
                BleHogp_Reset();
            }
            return true;
        }
        return false;
    }

    if (code == HCI_EVT_COMMAND_STATUS && len >= 6u) {
        const u16 opcode = static_cast<u16>(static_cast<u16>(evt[4]) |
                          (static_cast<u16>(evt[5]) << 8));
        if (opcode == HCI_OP_LE_CREATE_CONNECTION && g_state == BLE_CONNECTING) {
            if (evt[2] != 0x00u) {
                LogError("[BLE-HOGP] LE_Create_Connection status=0x%02X.", static_cast<unsigned>(evt[2]));
                BleHogp_Reset();
            }
            return true;
        }
        return false;
    }

    if (code != HCI_EVT_LE_META) return false;
    const u8 sub = evt[2];

    if (sub == LE_SUBEVT_CONN_COMPLETE && len >= 21u) {
        HandleConnectionComplete(evt, len, false);
        return true;
    }
    if (sub == LE_SUBEVT_ENH_CONN_COMPLETE && len >= 33u) {
        HandleConnectionComplete(evt, len, true);
        return true;
    }
    if ((sub == LE_SUBEVT_CONN_UPDATE_COMPLETE || sub == LE_SUBEVT_REMOTE_FEATURES) && len >= 6u) {
        const u16 handle = static_cast<u16>((static_cast<u16>(evt[4]) |
                            (static_cast<u16>(evt[5]) << 8)) & 0x0FFFu);
        if (handle == g_handle && g_handle != 0u) {
            return true;
        }
    }
    return false;
}

void BleHogp_OnAclPacket(u16 handle, u8 pbFlag, const u8* payload, u16 len) {
    if (handle != g_handle || !payload || len == 0u) return;

    if (pbFlag == 0x01u) {
        if (!g_rxActive || g_rxExpected == 0u ||
            static_cast<u32>(g_rxLen) + len > sizeof(g_rxBuf)) {
            g_rxActive = false;
            g_rxLen = 0;
            g_rxExpected = 0;
            return;
        }
        memcpy(g_rxBuf + g_rxLen, payload, len);
        g_rxLen = static_cast<u16>(g_rxLen + len);
    } else {
        if (len > sizeof(g_rxBuf)) return;
        g_rxActive = true;
        g_rxLen = len;
        g_rxExpected = 0;
        memcpy(g_rxBuf, payload, len);
        if (g_rxLen >= 4u) {
            const u16 l2Len = static_cast<u16>(static_cast<u16>(g_rxBuf[0]) |
                              (static_cast<u16>(g_rxBuf[1]) << 8));
            g_rxExpected = static_cast<u16>(4u + l2Len);
        }
    }

    if (g_rxExpected >= 4u && g_rxLen >= g_rxExpected) {
        const u16 cid = static_cast<u16>(static_cast<u16>(g_rxBuf[2]) |
                        (static_cast<u16>(g_rxBuf[3]) << 8));
        const u8* data = g_rxBuf + 4;
        const u16 dataLen = static_cast<u16>(g_rxExpected - 4u);
        if (cid == L2CAP_CID_ATT) {
            g_gatt.OnPdu(data, dataLen);
        } else if (cid == L2CAP_CID_SMP) {
            HandleSmp(data, dataLen);
        }
        g_rxActive = false;
        g_rxLen = 0;
        g_rxExpected = 0;
    }
}

void BleHogp_Tick(u32 elapsedMs) {
    if (g_suppressReconnectMs > elapsedMs) {
        g_suppressReconnectMs -= elapsedMs;
    } else {
        g_suppressReconnectMs = 0;
    }
    if (g_state == BLE_CONNECTING) {
        g_connectElapsedMs += elapsedMs;
        if (g_connectElapsedMs >= 15000u) {
            LogError("[BLE-HOGP] Timeout esperando LE Connection Complete (15 s); cancelando.");
            if (g_sendCmd) {
                g_sendCmd(HCI_OP_LE_CREATE_CONN_CANCEL, 0, 0);
            }
            BleHogp_Reset();
            return;
        }
    } else {
        g_connectElapsedMs = 0u;
    }
    ContinueKeyDistribution(elapsedMs);
    if (g_padReady) {
        g_idleMs += elapsedMs;
    }
}

bool BleHogp_GetPadState(HidPadState& out) {
    if (!g_padReady) return false;
    out = g_pad;
    return true;
}

bool BleHogp_IsPadReady() {
    return g_padReady;
}

bool BleHogp_IsReconnectSuppressed() {
    return g_suppressReconnectMs != 0u;
}

bool BleHogp_ConsumeGuidePressed() {
    const bool pressed = g_guidePending;
    g_guidePending = false;
    return pressed;
}

void BleHogp_SetRumble(u16 left, u16 right) {
    if (g_steamBle) return; // haptics Valve BLE no implementadas
    if (!g_padReady || g_gatt.OutputHandle() == 0u) return;
    if (left == g_lastRumbleLeft && right == g_lastRumbleRight) return;
    g_lastRumbleLeft = left;
    g_lastRumbleRight = right;

    // Output Report 0x03 de Xbox por HOGP (mismos valores que BT360).
    u8 rep[8];
    rep[0] = 0x03u;
    rep[1] = 0x00u;
    rep[2] = 0x00u;
    rep[3] = static_cast<u8>((static_cast<u32>(left) * 100u) / 255u);
    rep[4] = static_cast<u8>((static_cast<u32>(right) * 100u) / 255u);
    rep[5] = 0xFFu;
    rep[6] = 0x00u;
    rep[7] = 0x00u;

    u8 pdu[24];
    size_t n = 0;
    if (g_gatt.OutputWriteNoRsp()) {
        n = Ble_AttBuildWriteCmd(pdu, g_gatt.OutputHandle(), rep, sizeof(rep));
    } else {
        n = Ble_AttBuildWriteReq(pdu, g_gatt.OutputHandle(), rep, sizeof(rep));
    }
    if (n > 0u) {
        SendAtt(pdu, static_cast<u16>(n));
    }
}

void BleHogp_RequestDisconnect() {
    if (!g_sendCmd) return;
    g_suppressReconnectMs = 30000u;
    if (g_handle != 0u) {
        u8 params[3];
        PutLe16(params, g_handle);
        params[2] = 0x13u; // remote user terminated
        g_sendCmd(HCI_OP_DISCONNECT, params, sizeof(params));
    } else if (g_state == BLE_CONNECTING) {
        g_sendCmd(HCI_OP_LE_CREATE_CONN_CANCEL, 0, 0);
        BleHogp_Reset();
    }
}
