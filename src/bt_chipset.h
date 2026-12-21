#pragma once

#include "bt_chipset_db.h"

// ---------------------------------------------------------------------------
// Fase 3: interfaz comun de modulos de chipset (tipo btusb/btrtl/btbcm/btintel)
// ---------------------------------------------------------------------------

enum BtChipsetFamilyId {
    BTCHIP_GENERIC = 0,
    BTCHIP_CSR,
    BTCHIP_ACTIONS,
    BTCHIP_BARROT,
    BTCHIP_REALTEK,
    BTCHIP_BROADCOM,
    BTCHIP_INTEL,
    BTCHIP_MEDIATEK
};

// Valores alineados con BtFirmwareState (usb_bt_driver.h).
enum BtChipsetFwState {
    BTC_FW_NOT_ATTEMPTED = 0,
    BTC_FW_NOT_NEEDED    = 1,
    BTC_FW_LOADED        = 2,
    BTC_FW_MISSING       = 3,
    BTC_FW_FAILED        = 4
};

struct BtChipsetContext {
    // Identidad y version HCI actual (antes de firmware).
    u16  vendorId;
    u16  productId;
    u8   hciVersion;
    u8   lmpVersion;
    u16  hciRevision;
    u16  manufacturerId;
    u16  lmpSubversion;

    // Resultado de post_reset.
    u8   postHciVersion;
    u8   postLmpVersion;
    u16  postHciRevision;
    u16  postManufacturerId;
    u16  postLmpSubversion;

    u32  quirks;
    const char* appsDir;
    const char* fwOverride;   // dongle.ini firmware (NULL si no)
    const char* cfgOverride;  // dongle.ini config (NULL si no)
    u16  initDelayMs;
    u16  aclMtuOverride;

    u8   familyId;
    char familyName[24];

    u8   firmwareState;       // BtChipsetFwState
    bool firmwareRequired;
    char firmwareFile[64];
    char firmwareConfigFile[64];
    char reason[96];

    // Callbacks ejecutados en el hilo worker.
    bool (*sendHciCmdWait)(void* user, u16 opcode, const u8* params, u8 paramLen,
                           u8* outEvt, u16 outCap, u16* outLen, u32 timeoutMs);
    bool (*sendHciBulkOut)(void* user, u16 opcode, const u8* params, u8 paramLen);
    bool (*sendHciCmdWaitVendor)(void* user, u16 opcode, const u8* params, u8 paramLen,
                                 u8 expectedEvt, u8 expectedSubOp,
                                 u8* outEvt, u16 outCap, u16* outLen, u32 timeoutMs);
    void (*delayMs)(void* user, u32 ms);
    void* user;
};

struct BtChipsetOps {
    const char* name;
    bool (*match)(const BtChipsetContext* ctx);
    void (*apply_quirks)(BtChipsetContext* ctx);
    bool (*load_firmware)(BtChipsetContext* ctx);
    bool (*post_reset)(BtChipsetContext* ctx);
};

extern const BtChipsetOps kBtChipsetRealtek;
extern const BtChipsetOps kBtChipsetBroadcom;
extern const BtChipsetOps kBtChipsetGenericQuirks;
extern const BtChipsetOps kBtChipsetIntel;
extern const BtChipsetOps kBtChipsetMediatek;

// Selecciona modulo por deteccion (o por nombre de familia de dongle.ini).
const BtChipsetOps* BtChipset_Select(const BtChipsetContext* ctx, const char* familyOverride);
const BtChipsetOps* BtChipset_ByFamilyId(u8 familyId);

// Helper comun para modulos: HCI_Reset + Read_Local_Version y llenado de post*.
bool BtChipset_VerifyPostReset(BtChipsetContext* ctx);

// Helpers compartidos por modulos (definidos en bt_chipset.cpp).
bool BtChipset_SendHciWait(BtChipsetContext* ctx, u16 opcode, const u8* params, u8 plen,
                           u8* evt, u16 evtCap, u16* evtLen, u32 timeoutMs);
u8   BtChipset_EventStatus(const u8* evt, u16 len);
u16  BtChipset_Le16(const u8* p);
u32  BtChipset_Le32(const u8* p);
