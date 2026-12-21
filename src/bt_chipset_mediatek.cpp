#include "bt_chipset.h"
#include "firmware_store.h"
#include "logger.h"

#include <stdio.h>
#include <string.h>

namespace {

const u16 MTK_HCI_WMT = 0xFC6Fu;
const u16 MTK_HCI_READ_LOCAL_VER = 0x1001u;
const u8  MTK_EVT_WMT = 0xE4u;

const u8 WMT_OP_PATCH_DWNLD = 0x01u;
const u8 WMT_OP_FUNC_CTRL   = 0x06u;
const u8 WMT_OP_RESET       = 0x07u;

bool IsMtkPair(u16 vid, u16 pid) {
    switch (vid) {
        case 0x0E8Du:
            return (pid == 0x0608u || pid == 0x7663u || pid == 0x7668u ||
                    pid == 0x7921u || pid == 0x7922u || pid == 0x0600u ||
                    pid == 0x763Fu);
        case 0x13D3u:
            return (pid == 0x3560u || pid == 0x3563u || pid == 0x3564u || pid == 0x3567u ||
                    pid == 0x3568u || pid == 0x3578u || pid == 0x3583u);
        case 0x043Eu:
            return (pid == 0x310Cu || pid == 0x3109u);
        case 0x04CAu:
            return (pid == 0x3801u || pid == 0x3802u || pid == 0x3804u);
        case 0x0489u:
            return (pid == 0xE0C8u || pid == 0xE0E0u || pid == 0xE0F2u || pid == 0xE0CDu ||
                    pid == 0xE0D8u || pid == 0xE0D9u || pid == 0xE0E2u || pid == 0xE0E4u ||
                    pid == 0xE0F1u || pid == 0xE0F5u || pid == 0xE0F6u || pid == 0xE102u);
        case 0x35F5u:
            return (pid == 0x7922u);
        default:
            return false;
    }
}

bool WmtCommand(BtChipsetContext* ctx, u8 op, u8 flag, const u8* data, u16 dlen,
                u8* outEvt, u16 outCap, u16* outLen) {
    if (dlen > 250u) return false;
    if (!ctx || !ctx->sendHciCmdWaitVendor) return false;
    u8 params[255];
    params[0] = 0x01u; // dir host->dev
    params[1] = op;
    const u16 wlen = static_cast<u16>(dlen + 1u);
    params[2] = static_cast<u8>(wlen & 0xFFu);
    params[3] = static_cast<u8>((wlen >> 8) & 0xFFu);
    params[4] = flag;
    if (dlen > 0u && data) memcpy(&params[5], data, dlen);
    u8 evt[260];
    u16 len = 0;
    const bool ok = ctx->sendHciCmdWaitVendor(ctx->user, MTK_HCI_WMT, params,
                                              static_cast<u8>(5u + dlen),
                                              MTK_EVT_WMT, op, evt, sizeof(evt), &len, 2800u);
    if (outEvt && outCap > 0u) {
        const u16 copy = (len < outCap) ? len : outCap;
        memcpy(outEvt, evt, copy);
        if (outLen) *outLen = copy;
    } else if (outLen) {
        *outLen = 0u;
    }
    return ok;
}

// WMT_PATCH_DWNLD status: flag del evento WMT (evt[6]): 2 done, 1 progress, 0 undone.
u8 PatchStatusFromEvt(const u8* evt, u16 len) {
    if (!evt || len < 7u) return 0u;
    if (evt[6] == 2u) return 2u; // done
    if (evt[6] == 1u) return 1u; // progress
    return 0u;                   // undone -> descargar
}

bool LoadMtk79xx(BtChipsetContext* ctx, FwFile* fw, const char* name, u32 sectionCount) {
    const u8 kSecMapSize = 64u;
    LogInfo("[BT-FW][MTK] %s formato MT79xx/TLV (%u secciones), streaming...",
            name, static_cast<unsigned>(sectionCount));
    for (u32 i = 0u; i < sectionCount; ++i) {
        u8 map[64];
        const u32 mapOff = 96u + i * kSecMapSize;
        if (FwStore_ReadAt(fw, mapOff, map, sizeof(map)) != sizeof(map)) return false;
        const u32 secOffset = BtChipset_Le32(&map[4]);
        const u32 dlSize = BtChipset_Le32(&map[16]);
        if (dlSize == 0u) continue;
        if (secOffset > fw->size || dlSize > fw->size - secOffset) {
            LogError("[BT-FW][MTK] Seccion %u fuera de rango (off=%u size=%u fw=%u).",
                     static_cast<unsigned>(i), static_cast<unsigned>(secOffset),
                     static_cast<unsigned>(dlSize), static_cast<unsigned>(fw->size));
            return false;
        }
        bool alreadyDone = false;
        u8 evt[64]; u16 evtLen = 0;
        u8 initCmd[53];
        initCmd[0] = 0x00u; // legacy dl mode
        memcpy(initCmd + 1, &map[12], 52u);
        for (int retry = 0; retry < 20; ++retry) {
            if (!WmtCommand(ctx, WMT_OP_PATCH_DWNLD, 0u, initCmd, sizeof(initCmd),
                            evt, sizeof(evt), &evtLen)) {
                LogError("[BT-FW][MTK] WMT PATCH_DWNLD inicial fallo (seccion %u).",
                         static_cast<unsigned>(i));
                return false;
            }
            const u8 st = PatchStatusFromEvt(evt, evtLen);
            if (st == 2u) { alreadyDone = true; break; }
            if (st == 1u) {
                if (ctx->delayMs) ctx->delayMs(ctx->user, 100u);
                continue;
            }
            break; // undone -> descargar datos
        }
        if (alreadyDone) continue;

        u32 remaining = dlSize;
        u32 pos = 0u;
        bool first = true;
        while (remaining > 0u) {
            u16 chunk = (remaining > 250u) ? 250u : static_cast<u16>(remaining);
            u8 flag;
            if (first) flag = 0x01u; // start
            else if (remaining <= chunk) flag = 0x03u; // end
            else flag = 0x02u; // continue
            u8 data[250];
            if (FwStore_ReadAt(fw, secOffset + pos, data, chunk) != chunk) return false;
            if (!WmtCommand(ctx, WMT_OP_PATCH_DWNLD, flag, data, chunk,
                            evt, sizeof(evt), &evtLen)) {
                LogError("[BT-FW][MTK] Fallo bloque WMT seccion %u offset %u.",
                         static_cast<unsigned>(i), static_cast<unsigned>(pos));
                return false;
            }
            first = false;
            pos += chunk;
            remaining -= chunk;
        }
        LogInfo("[BT-FW][MTK] Seccion %u enviada (%u B).", static_cast<unsigned>(i),
                static_cast<unsigned>(dlSize));
    }
    if (ctx->delayMs) ctx->delayMs(ctx->user, 120u);
    return true;
}

bool LoadMtkLegacy(BtChipsetContext* ctx, FwFile* fw, const char* name) {
    if (fw->size < 30u) return false;
    LogInfo("[BT-FW][MTK] %s formato legacy (%u B), streaming...",
            name, static_cast<unsigned>(fw->size));
    u8 evt[64]; u16 evtLen = 0;
    u8 pwr = 1u;
    if (!WmtCommand(ctx, WMT_OP_FUNC_CTRL, 3u, &pwr, 1u, evt, sizeof(evt), &evtLen)) {
        LogError("[BT-FW][MTK] WMT FUNC_CTRL (power on RAM) fallo.");
        return false;
    }
    u32 remaining = fw->size - 30u;
    u32 pos = 30u;
    bool first = true;
    while (remaining > 0u) {
        const u16 chunk = (remaining > 250u) ? 250u : static_cast<u16>(remaining);
        u8 flag;
        if (first) flag = 0x01u;
        else if (remaining <= chunk) flag = 0x03u;
        else flag = 0x02u;
        u8 data[250];
        if (FwStore_ReadAt(fw, pos, data, chunk) != chunk) return false;
        if (!WmtCommand(ctx, WMT_OP_PATCH_DWNLD, flag, data, chunk, evt, sizeof(evt), &evtLen)) {
            LogError("[BT-FW][MTK] Fallo bloque legacy en offset %u.", static_cast<unsigned>(pos));
            return false;
        }
        first = false;
        pos += chunk;
        remaining -= chunk;
    }
    if (!WmtCommand(ctx, WMT_OP_RESET, 4u, NULL, 0u, evt, sizeof(evt), &evtLen)) {
        LogError("[BT-FW][MTK] WMT_RST fallo.");
        return false;
    }
    if (ctx->delayMs) ctx->delayMs(ctx->user, 20u);
    return true;
}

} // namespace

bool BtMediatek_Match(const BtChipsetContext* ctx) {
    if (!ctx) return false;
    return IsMtkPair(ctx->vendorId, ctx->productId);
}

void BtMediatek_ApplyQuirks(BtChipsetContext* ctx) {
    if (!ctx) return;
    ctx->familyId = BTCHIP_MEDIATEK;
    _snprintf(ctx->familyName, sizeof(ctx->familyName) - 1u, "MediaTek");
    ctx->familyName[sizeof(ctx->familyName) - 1u] = '\0';
    ctx->quirks |= BT_QUIRK_NEEDS_FIRMWARE_UPLOAD | BT_QUIRK_NO_SUSPEND | BT_QUIRK_SLOW_CMD;
}

bool BtMediatek_LoadFirmware(BtChipsetContext* ctx) {
    if (!ctx) return false;
    ctx->firmwareState = BTC_FW_NOT_ATTEMPTED;
    ctx->firmwareRequired = true;

    // Verificacion de estado ROM/HCI antes de descargar.
    u8 evt[260]; u16 evtLen = 0;
    if (!BtChipset_SendHciWait(ctx, MTK_HCI_READ_LOCAL_VER, NULL, 0u,
                               evt, sizeof(evt), &evtLen, 1400u) ||
        evtLen < 14u || evt[5] != 0x00u) {
        ctx->firmwareState = BTC_FW_FAILED;
        _snprintf(ctx->reason, sizeof(ctx->reason) - 1u,
                  "MediaTek: Read_Local_Version fallo; ROM no responde");
        ctx->reason[sizeof(ctx->reason) - 1u] = '\0';
        return false;
    }
    LogInfo("[BT-FW][MTK] ROM verificado: hci=0x%02X rev=0x%04X lmpSub=0x%04X",
            static_cast<unsigned>(evt[6]), static_cast<unsigned>(BtChipset_Le16(&evt[7])),
            static_cast<unsigned>(BtChipset_Le16(&evt[12])));

    const char* cand[12];
    char names[12][64];
    int count = 0;
    if (ctx->fwOverride && ctx->fwOverride[0]) {
        _snprintf(names[0], sizeof(names[0]) - 1u, "%s", ctx->fwOverride);
        names[0][sizeof(names[0]) - 1u] = '\0';
        cand[count++] = names[0];
    } else {
        static const char* const kMtkFw[] = {
            "BT_RAM_CODE_MT7922_1_1_hdr.bin",
            "BT_RAM_CODE_MT7902_1_1_hdr.bin",
            "BT_RAM_CODE_MT7961_1_2_hdr.bin",
            "BT_RAM_CODE_MT7961_1a_2_hdr.bin",
            "BT_RAM_CODE_MT7925_1_1_hdr.bin",
            "BT_RAM_CODE_MT6639_2_1_hdr.bin",
            "BT_RAM_CODE_MT7935_1_1_hdr.bin",
            "mt7663pr2h.bin",
            "mt7668pr2h.bin",
            "mt7622pr2h.bin"
        };
        for (int i = 0; i < static_cast<int>(sizeof(kMtkFw) / sizeof(kMtkFw[0])); ++i) {
            _snprintf(names[i], sizeof(names[i]) - 1u, "%s", kMtkFw[i]);
            names[i][sizeof(names[i]) - 1u] = '\0';
            cand[count++] = names[i];
        }
        // Respaldo de instaladores antiguos que extraian bt_<vid>_<pid>_fw.bin.
        if (count < 12) {
            _snprintf(names[count], sizeof(names[count]) - 1u, "bt_%04x_%04x_fw.bin",
                      static_cast<unsigned>(ctx->vendorId), static_cast<unsigned>(ctx->productId));
            names[count][sizeof(names[count]) - 1u] = '\0';
            cand[count] = names[count];
            ++count;
        }
    }
    char path[320], root[260];
    const char* foundName = NULL;
    bool found = false;
    if (ctx->fwOverride && ctx->fwOverride[0]) {
        found = FwStore_FindFirmware(ctx->appsDir, cand[0], path, sizeof(path), root, sizeof(root));
        if (found) foundName = cand[0];
    } else {
        found = FwStore_FindAnyFirmware(ctx->appsDir, cand, count, &foundName,
                                        path, sizeof(path), root, sizeof(root));
    }
    const char* expected = foundName ? foundName : cand[0];
    if (!found) {
        _snprintf(ctx->firmwareFile, sizeof(ctx->firmwareFile) - 1u, "%s", expected);
        ctx->firmwareFile[sizeof(ctx->firmwareFile) - 1u] = '\0';
        ctx->firmwareState = BTC_FW_MISSING;
        _snprintf(ctx->reason, sizeof(ctx->reason) - 1u,
                  "Firmware no encontrado en %s (%s)", FwStore_GetRootsLabel(), expected);
        ctx->reason[sizeof(ctx->reason) - 1u] = '\0';
        LogError("[BT-FW][MTK] %s", ctx->reason);
        return false;
    }
    _snprintf(ctx->firmwareFile, sizeof(ctx->firmwareFile) - 1u, "%s", foundName);
    ctx->firmwareFile[sizeof(ctx->firmwareFile) - 1u] = '\0';

    FwFile fw;
    if (!FwStore_Open(path, &fw)) {
        ctx->firmwareState = BTC_FW_FAILED;
        _snprintf(ctx->reason, sizeof(ctx->reason) - 1u, "No se pudo abrir %s", path);
        ctx->reason[sizeof(ctx->reason) - 1u] = '\0';
        return false;
    }

    bool is79xx = false;
    u32 sectionCount = 0u;
    if (fw.size >= 96u) {
        u8 gd[4];
        if (FwStore_ReadAt(&fw, 44u, gd, 4u) == 4u) {
            sectionCount = BtChipset_Le32(gd);
            if (sectionCount > 0u && sectionCount <= 32u &&
                static_cast<u32>(fw.size) >= 96u + sectionCount * 64u) {
                is79xx = true;
            }
        }
    }
    bool ok = is79xx ? LoadMtk79xx(ctx, &fw, foundName, sectionCount)
                     : LoadMtkLegacy(ctx, &fw, foundName);
    FwStore_Close(&fw);
    if (!ok) {
        ctx->firmwareState = BTC_FW_FAILED;
        if (ctx->reason[0] == '\0') {
            _snprintf(ctx->reason, sizeof(ctx->reason) - 1u, "Fallo cargando %s", foundName);
            ctx->reason[sizeof(ctx->reason) - 1u] = '\0';
        }
        return false;
    }
    ctx->firmwareState = BTC_FW_LOADED;
    ctx->firmwareRequired = true;
    ctx->reason[0] = '\0';
    LogInfo("[BT-FW][MTK] Firmware %s cargado correctamente.", foundName);
    return true;
}

bool BtMediatek_PostReset(BtChipsetContext* ctx) {
    return BtChipset_VerifyPostReset(ctx);
}

const BtChipsetOps kBtChipsetMediatek = {
    "btmtk",
    BtMediatek_Match,
    BtMediatek_ApplyQuirks,
    BtMediatek_LoadFirmware,
    BtMediatek_PostReset
};
