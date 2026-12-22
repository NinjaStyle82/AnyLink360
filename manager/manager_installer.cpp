#include "manager_installer.h"
#include "manager_https.h"
#include "manager_firmware.h"
#include "manager_update.h"
#include "i18n.h"
#include "../src/anylink_ipc.h"
#include "../src/build_id.h"

#include <xtl.h>
#include <winsockx.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

void ManagerLog(const char* fmt, ...);

#define ANYLINK_INSTALL_RELEASE_BASE "https://github.com/Tupapa2712/AnyLink360/releases/latest/download/"

typedef struct _ANSI_STRING_INST {
    USHORT Length;
    USHORT MaximumLength;
    PCHAR  Buffer;
} ANSI_STRING_INST;

extern "C" {
    HRESULT __stdcall ObCreateSymbolicLink(ANSI_STRING_INST* linkName, ANSI_STRING_INST* deviceName);
    VOID    __stdcall HalReturnToFirmware(DWORD dwPowerDownMode);
    LONG    __stdcall XexGetModuleHandle(LPCSTR moduleName, PHANDLE hand);
}

namespace {

static volatile LONG g_lockState = 0;
static CRITICAL_SECTION g_lock;
static volatile LONG g_busy = 0;
static volatile LONG g_startupUpdBusy = 0;
static AnyLinkInstallerSnapshot g_snap;
static AnyLinkInstallerOptions g_opts;
static AnyLinkStartupUpdateInfo g_startupUpd;
static bool g_startupPluginActive = false;
static unsigned long g_startupPluginVersion = 0u;

static void EnsureLock() {
    if (InterlockedCompareExchange(&g_lockState, 1, 0) == 0) {
        InitializeCriticalSection(&g_lock);
        InterlockedExchange(&g_lockState, 2);
    } else {
        while (InterlockedCompareExchange(&g_lockState, 0, 0) == 1) {
            Sleep(1);
        }
    }
}

static void SetSnap(unsigned long state, unsigned long progress, const char* step, const char* msg) {
    EnsureLock();
    EnterCriticalSection(&g_lock);
    g_snap.state = state;
    g_snap.progress = progress;
    if (step) {
        _snprintf(g_snap.stepText, sizeof(g_snap.stepText) - 1u, "%s", step);
        g_snap.stepText[sizeof(g_snap.stepText) - 1u] = '\0';
    }
    if (msg) {
        _snprintf(g_snap.message, sizeof(g_snap.message) - 1u, "%s", msg);
        g_snap.message[sizeof(g_snap.message) - 1u] = '\0';
    }
    LeaveCriticalSection(&g_lock);
}

static void SetSnapFmt(unsigned long state, unsigned long progress, const char* step, const char* fmt, ...) {
    char buf[320];
    buf[0] = '\0';
    if (fmt) {
        va_list ap;
        va_start(ap, fmt);
        _vsnprintf(buf, sizeof(buf) - 1u, fmt, ap);
        va_end(ap);
        buf[sizeof(buf) - 1u] = '\0';
    }
    SetSnap(state, progress, step, buf);
}

static void MountLink(const char* name, const char* dev) {
    char linkBuf[32];
    char devBuf[64];
    _snprintf(linkBuf, sizeof(linkBuf) - 1u, "\\??\\%s", name);
    linkBuf[sizeof(linkBuf) - 1u] = '\0';
    _snprintf(devBuf, sizeof(devBuf) - 1u, "%s", dev);
    devBuf[sizeof(devBuf) - 1u] = '\0';
    ANSI_STRING_INST sLink = { static_cast<USHORT>(strlen(linkBuf)), static_cast<USHORT>(strlen(linkBuf) + 1u), linkBuf };
    ANSI_STRING_INST sDev  = { static_cast<USHORT>(strlen(devBuf)),  static_cast<USHORT>(strlen(devBuf) + 1u),  devBuf };
    ObCreateSymbolicLink(&sLink, &sDev);
}

static void EnsureAllDriveLinks() {
    MountLink("Hdd1:", "\\Device\\Harddisk0\\Partition1");
    MountLink("Hdd:",  "\\Device\\Harddisk0\\Partition1");
    MountLink("Usb0:", "\\Device\\Mass0");
    MountLink("Usb1:", "\\Device\\Mass1");
    MountLink("Usb2:", "\\Device\\Mass2");
    MountLink("Usb3:", "\\Device\\Mass3");
    MountLink("IntMu:", "\\Device\\BuiltInMuSfc");
}

static bool FileExists(const char* path);
static bool ReadTextFile(const char* path, char* out, size_t outCap);
static bool VerifyXex2Magic(const char* path);
static bool CopyFileBinary(const char* src, const char* dst);
static bool ReplaceFileAtomic(const char* tmpPath, const char* dstPath);
static bool ParseKeyValueLine(const char* text, const char* key, char* out, size_t outCap);

static unsigned int ReadU32BE_Inst(const unsigned char* p) {
    return (static_cast<unsigned int>(p[0]) << 24) |
           (static_cast<unsigned int>(p[1]) << 16) |
           (static_cast<unsigned int>(p[2]) << 8) |
           static_cast<unsigned int>(p[3]);
}

// Verifica que un .asset RXEA tenga cabecera valida de Aurora (PackedMips=1 /
// th[12]==0x0A00 y formato DXT5 0x54 o RGBA8 0x46; rechaza los DXT1 0x52 / 0x200
// defectuosos que Aurora no renderiza).
static bool IsValidAuroraAssetFile(const char* path) {
    if (!path || !path[0]) return false;
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    unsigned char hdr[2048];
    const size_t n = fread(hdr, 1u, sizeof(hdr), f);
    fclose(f);
    if (n != sizeof(hdr)) return false;
    if (memcmp(hdr, "RXEA", 4u) != 0) return false;
    const unsigned int ver = ReadU32BE_Inst(hdr + 4u);
    const unsigned int dlen = ReadU32BE_Inst(hdr + 8u);
    const unsigned int flags = ReadU32BE_Inst(hdr + 12u);
    if (ver != 1u || dlen == 0u || flags == 0u) return false;
    for (int slot = 0; slot < 6; ++slot) {
        if ((flags & (1u << slot)) == 0u) continue;
        const unsigned char* th = hdr + 0x14u + static_cast<unsigned int>(slot) * 0x40u + 12u;
        const unsigned int c1 = ReadU32BE_Inst(th + 8u * 4u);
        const unsigned int c5 = ReadU32BE_Inst(th + 12u * 4u);
        if ((c1 & 0x3Fu) == 0x12u) return false; // DXT1 linear rechazado por Aurora
        if ((c5 & 0x0800u) == 0u) return false;  // falta PackedMips (0x0A00)
    }
    return true;
}

static unsigned int ReadU32LE_Inst(const unsigned char* p) {
    return static_cast<unsigned int>(p[0]) |
           (static_cast<unsigned int>(p[1]) << 8) |
           (static_cast<unsigned int>(p[2]) << 16) |
           (static_cast<unsigned int>(p[3]) << 24);
}

static unsigned short ReadU16LE_Inst(const unsigned char* p) {
    return static_cast<unsigned short>(static_cast<unsigned int>(p[0]) |
                                       (static_cast<unsigned int>(p[1]) << 8));
}

static bool UnpackAssetsPackFile(const char* packPath, const char* appsDir,
                                 const char* mgrDir, unsigned long* outCount) {
    if (outCount) *outCount = 0u;
    FILE* f = fopen(packPath, "rb");
    if (!f) return false;
    unsigned char hdr[16];
    if (fread(hdr, 1u, 16u, f) != 16u || memcmp(hdr, "ALFWPACK", 8u) != 0) {
        fclose(f);
        return false;
    }
    const unsigned int fmtVer = ReadU32LE_Inst(hdr + 8u);
    const unsigned int count  = ReadU32LE_Inst(hdr + 12u);
    if (fmtVer != 1u || count == 0u || count > 32u) {
        fclose(f);
        return false;
    }

    char auroraDir[280];
    _snprintf(auroraDir, sizeof(auroraDir) - 1u, "%s\\aurora_assets", mgrDir);
    auroraDir[sizeof(auroraDir) - 1u] = '\0';
    CreateDirectoryA(appsDir, NULL);
    CreateDirectoryA(mgrDir, NULL);
    CreateDirectoryA(auroraDir, NULL);

    static unsigned char s_copyBuf[8192];
    unsigned long extracted = 0u;
    bool ok = true;
    for (unsigned int i = 0u; i < count; ++i) {
        unsigned char nlenBuf[2];
        if (fread(nlenBuf, 1u, 2u, f) != 2u) { ok = false; break; }
        const unsigned int nlen = ReadU16LE_Inst(nlenBuf);
        if (nlen == 0u || nlen >= 96u) { ok = false; break; }
        char name[96];
        if (fread(name, 1u, nlen, f) != nlen) { ok = false; break; }
        name[nlen] = '\0';
        unsigned char dlenBuf[4];
        if (fread(dlenBuf, 1u, 4u, f) != 4u) { ok = false; break; }
        const unsigned int dlen = ReadU32LE_Inst(dlenBuf);
        if (dlen > 16u * 1024u * 1024u) { ok = false; break; }

        char dst[300];
        dst[0] = '\0';
        if (_stricmp(name, "GCFFFF3601.asset") == 0 ||
            _stricmp(name, "BKFFFF3601.asset") == 0 ||
            _stricmp(name, "GLFFFF3601.asset") == 0) {
            _snprintf(dst, sizeof(dst) - 1u, "%s\\%s", auroraDir, name);
        } else if (_stricmp(name, "nxeart") == 0) {
            _snprintf(dst, sizeof(dst) - 1u, "%s\\nxeart", mgrDir);
        } else if (_stricmp(name, "xw.presets") == 0) {
            _snprintf(dst, sizeof(dst) - 1u, "%s\\xw.presets", appsDir);
        }
        dst[sizeof(dst) - 1u] = '\0';

        FILE* outF = NULL;
        char tmpDst[320];
        tmpDst[0] = '\0';
        if (dst[0] != '\0') {
            _snprintf(tmpDst, sizeof(tmpDst) - 1u, "%s.tmp", dst);
            tmpDst[sizeof(tmpDst) - 1u] = '\0';
            outF = fopen(tmpDst, "wb");
        }

        unsigned int rem = dlen;
        while (rem > 0u) {
            const size_t chunk = (rem > sizeof(s_copyBuf)) ? sizeof(s_copyBuf) : static_cast<size_t>(rem);
            if (fread(s_copyBuf, 1u, chunk, f) != chunk) { ok = false; break; }
            if (outF && fwrite(s_copyBuf, 1u, chunk, outF) != chunk) {
                fclose(outF);
                outF = NULL;
                DeleteFileA(tmpDst);
                ok = false;
                break;
            }
            rem -= static_cast<unsigned int>(chunk);
        }
        if (outF) {
            fflush(outF);
            fclose(outF);
            if (ok && ReplaceFileAtomic(tmpDst, dst)) {
                ++extracted;
            } else {
                DeleteFileA(tmpDst);
            }
        }
        if (!ok) break;
    }
    fclose(f);
    if (outCount) *outCount = extracted;
    return ok && extracted > 0u;
}

static void SyncOneAuroraGameDataDir(const char* gdDir, const char srcPath[3][300],
                                     const char* const kAssetNames[3], unsigned long& syncedFolders) {
    if (!gdDir || !gdDir[0]) return;
    const DWORD attr = GetFileAttributesA(gdDir);
    if (attr == 0xFFFFFFFFu || (attr & FILE_ATTRIBUTE_DIRECTORY) == 0u) return;

    unsigned long matchedHere = 0u;
    char pattern[340];
    _snprintf(pattern, sizeof(pattern) - 1u, "%s\\FFFF3601_*", gdDir);
    pattern[sizeof(pattern) - 1u] = '\0';
    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(pattern, &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0u) continue;
            for (int i = 0; i < 3; ++i) {
                if (!FileExists(srcPath[i])) continue;
                char dst[360];
                _snprintf(dst, sizeof(dst) - 1u, "%s\\%s\\%s", gdDir, fd.cFileName, kAssetNames[i]);
                dst[sizeof(dst) - 1u] = '\0';
                CopyFileBinary(srcPath[i], dst);
            }
            ++matchedHere;
            ++syncedFolders;
        } while (FindNextFileA(hFind, &fd));
        FindClose(hFind);
    }

    // Si Aurora existe pero aun no creo ninguna carpeta FFFF3601_*, crear
    // FFFF3601_00000000 para que detecte la portada y fondo de inmediato.
    if (matchedHere == 0u) {
        char defSub[340];
        _snprintf(defSub, sizeof(defSub) - 1u, "%s\\FFFF3601_00000000", gdDir);
        defSub[sizeof(defSub) - 1u] = '\0';
        CreateDirectoryA(defSub, NULL);
        bool copiedAny = false;
        for (int i = 0; i < 3; ++i) {
            if (!FileExists(srcPath[i])) continue;
            char dst[360];
            _snprintf(dst, sizeof(dst) - 1u, "%s\\%s", defSub, kAssetNames[i]);
            dst[sizeof(dst) - 1u] = '\0';
            if (CopyFileBinary(srcPath[i], dst)) copiedAny = true;
        }
        if (copiedAny) ++syncedFolders;
    }
}

static void SyncAuroraGameDataCovers(const char* driveRoot, const char* mgrDir) {
    static const char* const kAssetNames[3] = {
        "GCFFFF3601.asset", "BKFFFF3601.asset", "GLFFFF3601.asset"
    };
    static const char* const kAuroraFolders[10] = {
        "Aurora", "AuroraLaunch", "Apps\\Aurora", "Dash\\Aurora",
        "Dashboard\\Aurora", "Dashboards\\Aurora", "Homebrew\\Aurora",
        "Aurora 0.7b", "Aurora 0.7b.2", "Freestyle"
    };
    char srcPath[3][300];
    bool anySrc = false;
    for (int i = 0; i < 3; ++i) {
        _snprintf(srcPath[i], sizeof(srcPath[i]) - 1u, "%s\\aurora_assets\\%s", mgrDir, kAssetNames[i]);
        srcPath[i][sizeof(srcPath[i]) - 1u] = '\0';
        if (IsValidAuroraAssetFile(srcPath[i])) anySrc = true;
    }
    if (!anySrc) return;

    unsigned long syncedFolders = 0u;

    // 1) Detectar el dashboard configurado en Default= de launch.ini (funciona
    //    aunque el usuario tenga Aurora en una ruta personalizada).
    static const char* const kInis[2] = { "Hdd1:\\launch.ini", "Usb0:\\launch.ini" };
    char iniBuf[4096];
    for (int k = 0; k < 2; ++k) {
        if (!ReadTextFile(kInis[k], iniBuf, sizeof(iniBuf))) continue;
        char defVal[260];
        if (!ParseKeyValueLine(iniBuf, "Default", defVal, sizeof(defVal))) continue;
        char dashDir[280];
        dashDir[0] = '\0';
        if (_strnicmp(defVal, "Hdd:\\", 5u) == 0) {
            _snprintf(dashDir, sizeof(dashDir) - 1u, "Hdd1:\\%s", defVal + 5);
        } else if (_strnicmp(defVal, "Usb:\\", 5u) == 0) {
            _snprintf(dashDir, sizeof(dashDir) - 1u, "Usb0:\\%s", defVal + 5);
        } else {
            _snprintf(dashDir, sizeof(dashDir) - 1u, "%s", defVal);
        }
        dashDir[sizeof(dashDir) - 1u] = '\0';
        char* slash = strrchr(dashDir, '\\');
        if (slash) {
            *slash = '\0';
            char gdDir[320];
            _snprintf(gdDir, sizeof(gdDir) - 1u, "%s\\Data\\GameData", dashDir);
            gdDir[sizeof(gdDir) - 1u] = '\0';
            SyncOneAuroraGameDataDir(gdDir, srcPath, kAssetNames, syncedFolders);
        }
    }

    // 2) Recorrer tambien las carpetas habituales de Aurora en driveRoot, Hdd1: y Usb0:.
    const char* roots[3];
    int rootCount = 0;
    if (driveRoot && driveRoot[0]) roots[rootCount++] = driveRoot;
    if (!driveRoot || _stricmp(driveRoot, "Hdd1:") != 0) roots[rootCount++] = "Hdd1:";
    if (!driveRoot || _stricmp(driveRoot, "Usb0:") != 0) roots[rootCount++] = "Usb0:";

    for (int r = 0; r < rootCount; ++r) {
        for (int a = 0; a < 10; ++a) {
            char gdDir[320];
            _snprintf(gdDir, sizeof(gdDir) - 1u, "%s\\%s\\Data\\GameData",
                      roots[r], kAuroraFolders[a]);
            gdDir[sizeof(gdDir) - 1u] = '\0';
            SyncOneAuroraGameDataDir(gdDir, srcPath, kAssetNames, syncedFolders);
        }
    }
    if (syncedFolders > 0u) {
        ManagerLog("[INSTALLER] Synced Aurora GameData covers into %lu FFFF3601_* folder(s).", syncedFolders);
    }
}

static void EnsureAndInstallManagerAssets(const char* driveRoot, const char* appsDir,
                                          const char* mgrDir, const char* curMgrPath,
                                          const char* cachedManifest, bool allowOnline,
                                          bool updateUiSnap = true) {
    char auroraDir[280];
    _snprintf(auroraDir, sizeof(auroraDir) - 1u, "%s\\aurora_assets", mgrDir);
    auroraDir[sizeof(auroraDir) - 1u] = '\0';
    CreateDirectoryA(appsDir, NULL);
    CreateDirectoryA(mgrDir, NULL);
    CreateDirectoryA(auroraDir, NULL);

    static const char* const kAssetNames[3] = {
        "GCFFFF3601.asset", "BKFFFF3601.asset", "GLFFFF3601.asset"
    };

    // 1) Copiar assets locales si el Manager se lanzo desde otra carpeta/USB que ya los traia.
    if (curMgrPath && curMgrPath[0] != '\0') {
        char curDir[260];
        _snprintf(curDir, sizeof(curDir) - 1u, "%s", curMgrPath);
        curDir[sizeof(curDir) - 1u] = '\0';
        char* lastSlash = NULL;
        for (char* p = curDir; *p; ++p) {
            if (*p == '\\' || *p == '/') lastSlash = p;
        }
        if (lastSlash) {
            *lastSlash = '\0';
            if (_stricmp(curDir, mgrDir) != 0) {
                for (int i = 0; i < 3; ++i) {
                    char s[300], d[300];
                    _snprintf(s, sizeof(s) - 1u, "%s\\aurora_assets\\%s", curDir, kAssetNames[i]);
                    _snprintf(d, sizeof(d) - 1u, "%s\\%s", auroraDir, kAssetNames[i]);
                    s[sizeof(s) - 1u] = '\0';
                    d[sizeof(d) - 1u] = '\0';
                    if (FileExists(s) && !FileExists(d)) CopyFileBinary(s, d);
                }
                char sNxe[300], dNxe[300];
                _snprintf(sNxe, sizeof(sNxe) - 1u, "%s\\nxeart", curDir);
                _snprintf(dNxe, sizeof(dNxe) - 1u, "%s\\nxeart", mgrDir);
                sNxe[sizeof(sNxe) - 1u] = '\0';
                dNxe[sizeof(dNxe) - 1u] = '\0';
                if (FileExists(sNxe) && !FileExists(dNxe)) CopyFileBinary(sNxe, dNxe);

                char sPre[300], dPre[300];
                _snprintf(sPre, sizeof(sPre) - 1u, "%s\\..\\AnyLink 360\\xw.presets", curDir);
                _snprintf(dPre, sizeof(dPre) - 1u, "%s\\xw.presets", appsDir);
                sPre[sizeof(sPre) - 1u] = '\0';
                dPre[sizeof(dPre) - 1u] = '\0';
                if (FileExists(sPre) && !FileExists(dPre)) CopyFileBinary(sPre, dPre);
            }
        }
    }

    // 2) Verificar si falta o esta obsoleto alguno de los 5 archivos (portadas Aurora, nxeart o xw.presets).
    bool anyMissing = false;
    for (int i = 0; i < 3; ++i) {
        char p[300];
        _snprintf(p, sizeof(p) - 1u, "%s\\%s", auroraDir, kAssetNames[i]);
        p[sizeof(p) - 1u] = '\0';
        if (!IsValidAuroraAssetFile(p)) anyMissing = true;
    }
    char pNxe[300], pPre[300];
    _snprintf(pNxe, sizeof(pNxe) - 1u, "%s\\nxeart", mgrDir);
    _snprintf(pPre, sizeof(pPre) - 1u, "%s\\xw.presets", appsDir);
    pNxe[sizeof(pNxe) - 1u] = '\0';
    pPre[sizeof(pPre) - 1u] = '\0';
    if (!FileExists(pNxe) || !FileExists(pPre)) anyMissing = true;

    // 3) Si falta alguno o tiene formato antiguo/invalido y hay conexion, descargar AnyLink360_assets.pack con SHA-256.
    if (anyMissing && allowOnline) {
        if (updateUiSnap) {
            SetSnap(ANYLINK_INSTALL_WORKING, 94u, "5/5 Manager Assets", "Downloading covers & assets from GitHub...");
        }
        static char s_fallbackMan[4096];
        const char* man = (cachedManifest && cachedManifest[0] != '\0') ? cachedManifest : NULL;
        char err[256];
        err[0] = '\0';
        if (!man) {
            size_t mLen = 0u;
            if (AnyLinkHttpsGet(ANYLINK_INSTALL_RELEASE_BASE "update.txt",
                                s_fallbackMan, sizeof(s_fallbackMan), &mLen,
                                NULL, sizeof(s_fallbackMan) - 1u,
                                NULL, 0u, NULL, NULL, err, sizeof(err))) {
                man = s_fallbackMan;
            }
        }
        char packName[96];
        char expectedSha[80];
        if (man &&
            ParseKeyValueLine(man, "assets", packName, sizeof(packName)) &&
            ParseKeyValueLine(man, "sha256_assets", expectedSha, sizeof(expectedSha))) {
            char url[320];
            _snprintf(url, sizeof(url) - 1u, "%s%s", ANYLINK_INSTALL_RELEASE_BASE, packName);
            url[sizeof(url) - 1u] = '\0';
            char tmpPack[300];
            _snprintf(tmpPack, sizeof(tmpPack) - 1u, "%s\\assets_pack.tmp", appsDir);
            tmpPack[sizeof(tmpPack) - 1u] = '\0';
            FILE* fOut = fopen(tmpPack, "wb");
            if (fOut) {
                char gotSha[80];
                gotSha[0] = '\0';
                const bool dlOk = AnyLinkHttpsGet(url, NULL, 0u, NULL, fOut, 24ull * 1024ull * 1024ull,
                                                  gotSha, sizeof(gotSha), NULL, NULL, err, sizeof(err));
                fflush(fOut);
                fclose(fOut);
                if (dlOk && LaunchIni_EqualsNoCase(gotSha, expectedSha)) {
                    unsigned long extracted = 0u;
                    if (UnpackAssetsPackFile(tmpPack, appsDir, mgrDir, &extracted)) {
                        ManagerLog("[INSTALLER] Downloaded and installed %lu Manager asset(s) from %s (sha256 OK).",
                                   extracted, packName);
                    } else {
                        ManagerLog("[INSTALLER] WARNING: failed unpacking %s.", packName);
                    }
                } else {
                    ManagerLog("[INSTALLER] WARNING: assets pack download/SHA256 failed (%s).",
                               err[0] ? err : "sha256 mismatch");
                }
                DeleteFileA(tmpPack);
            }
        } else {
            ManagerLog("[INSTALLER] Note: update.txt has no assets pack entry; skipped online asset download.");
        }
    }

    // 4) Actualizar tambien Aurora\Data\GameData\FFFF3601_* si Aurora ya indexo el Manager.
    SyncAuroraGameDataCovers(driveRoot, mgrDir);
}

static void NormalizeXexPathForCmp(const char* in, char* out, size_t outCap) {
    if (!out || outCap == 0u) return;
    out[0] = '\0';
    if (!in || !in[0]) return;
    char tmp[300];
    _snprintf(tmp, sizeof(tmp) - 1u, "%s", in);
    tmp[sizeof(tmp) - 1u] = '\0';
    for (char* p = tmp; *p; ++p) {
        if (*p == '/') *p = '\\';
    }
    const char* p = tmp;
    if (_strnicmp(p, "\\??\\", 4u) == 0) p += 4;
    if (_strnicmp(p, "Hdd:\\", 5u) == 0) {
        _snprintf(out, outCap - 1u, "Hdd1:\\%s", p + 5);
    } else if (_strnicmp(p, "Usb:\\", 5u) == 0) {
        _snprintf(out, outCap - 1u, "Usb0:\\%s", p + 5);
    } else {
        _snprintf(out, outCap - 1u, "%s", p);
    }
    out[outCap - 1u] = '\0';
}

static bool IsSafeStandaloneXexToAutoDelete(const char* candPath, const char* keepPath) {
    if (!candPath || !candPath[0]) return false;
    char normCand[300], normKeep[300];
    NormalizeXexPathForCmp(candPath, normCand, sizeof(normCand));
    NormalizeXexPathForCmp(keepPath, normKeep, sizeof(normKeep));
    if (normCand[0] == '\0') return false;
    // Nunca borrar la copia instalada, ni rutas relativas/sistema (game:/d:/flash:).
    if (_strnicmp(normCand, "game:", 5u) == 0 ||
        _strnicmp(normCand, "d:", 2u) == 0 ||
        _strnicmp(normCand, "flash:", 6u) == 0) {
        return false;
    }
    if (normKeep[0] != '\0' && _stricmp(normCand, normKeep) == 0) {
        return false;
    }
    const size_t len = strlen(normCand);
    if (len < 5u || _stricmp(normCand + len - 4u, ".xex") != 0) {
        return false;
    }
    // Nunca borrar un default.xex ya ubicado en la carpeta definitiva del Manager.
    const char* mgrTail = "\\Apps\\AnyLink 360 Manager\\default.xex";
    const size_t tailLen = strlen(mgrTail);
    if (len >= tailLen && _stricmp(normCand + len - tailLen, mgrTail) == 0) {
        return false;
    }
    return true;
}

static void CleanupDeferredStandaloneInstallerXex() {
    static const char* const kMarkers[2] = {
        "Hdd1:\\Apps\\AnyLink 360\\cleanup_xex.txt",
        "Usb0:\\Apps\\AnyLink 360\\cleanup_xex.txt"
    };
    char runningPath[260];
    runningPath[0] = '\0';
    AnyLinkUpdate_GetManagerPath(runningPath, sizeof(runningPath));

    for (int i = 0; i < 2; ++i) {
        char savedPath[300];
        savedPath[0] = '\0';
        FILE* f = fopen(kMarkers[i], "rb");
        if (!f) continue;
        const size_t n = fread(savedPath, 1u, sizeof(savedPath) - 1u, f);
        fclose(f);
        savedPath[n] = '\0';
        while (n > 0u) {
            const size_t cur = strlen(savedPath);
            if (cur == 0u) break;
            const char c = savedPath[cur - 1u];
            if (c == '\r' || c == '\n' || c == ' ' || c == '\t') savedPath[cur - 1u] = '\0';
            else break;
        }
        if (IsSafeStandaloneXexToAutoDelete(savedPath, runningPath)) {
            if (!FileExists(savedPath) || DeleteFileA(savedPath)) {
                ManagerLog("[INSTALLER] Deferred cleanup removed standalone XEX: %s", savedPath);
                DeleteFileA(kMarkers[i]);
            }
        } else if (savedPath[0] == '\0' || !FileExists(savedPath)) {
            DeleteFileA(kMarkers[i]);
        }
    }
}

static void AutoDeleteStandaloneInstallerXex(const char* curMgrPath,
                                             const char* dstMgrPath,
                                             const char* appsDir) {
    if (!IsSafeStandaloneXexToAutoDelete(curMgrPath, dstMgrPath)) return;
    if (!FileExists(dstMgrPath) || !VerifyXex2Magic(dstMgrPath)) return;

    if (DeleteFileA(curMgrPath)) {
        ManagerLog("[INSTALLER] Auto-deleted standalone installer XEX: %s", curMgrPath);
        return;
    }
    // Fallback: si el kernel retuvo el handle del XEX en ejecucion, dejar marcador
    // para que el nuevo Manager instalado lo elimine automaticamente al abrirse.
    char marker[300];
    _snprintf(marker, sizeof(marker) - 1u, "%s\\cleanup_xex.txt", appsDir);
    marker[sizeof(marker) - 1u] = '\0';
    FILE* f = fopen(marker, "wb");
    if (f) {
        fwrite(curMgrPath, 1u, strlen(curMgrPath), f);
        fflush(f);
        fclose(f);
        ManagerLog("[INSTALLER] Scheduled deferred cleanup of standalone XEX: %s", curMgrPath);
    }
}

static bool FileExists(const char* path) {
    if (!path || !path[0]) return false;
    const DWORD attrs = GetFileAttributesA(path);
    return attrs != 0xFFFFFFFFu && (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0u;
}

static bool DirExists(const char* path) {
    if (!path || !path[0]) return false;
    const DWORD attrs = GetFileAttributesA(path);
    return attrs != 0xFFFFFFFFu && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0u;
}

static bool DriveWritable(const char* driveRoot) {
    if (!driveRoot || !driveRoot[0]) return false;
    char probe[128];
    _snprintf(probe, sizeof(probe) - 1u, "%s\\.__al_probe.tmp", driveRoot);
    probe[sizeof(probe) - 1u] = '\0';
    FILE* f = fopen(probe, "wb");
    if (!f) return false;
    fclose(f);
    DeleteFileA(probe);
    return true;
}

static bool VerifyXex2Magic(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    unsigned char hdr[4];
    const bool ok = (fread(hdr, 1, 4, f) == 4 &&
                     hdr[0] == 'X' && hdr[1] == 'E' && hdr[2] == 'X' && hdr[3] == '2');
    fclose(f);
    return ok;
}

static bool CopyFileBinary(const char* src, const char* dst) {
    if (!src || !dst || _stricmp(src, dst) == 0) return true;
    FILE* in = fopen(src, "rb");
    if (!in) return false;
    FILE* out = fopen(dst, "wb");
    if (!out) {
        fclose(in);
        return false;
    }
    static unsigned char buf[16384];
    bool ok = true;
    for (;;) {
        const size_t n = fread(buf, 1, sizeof(buf), in);
        if (n > 0u) {
            if (fwrite(buf, 1, n, out) != n) {
                ok = false;
                break;
            }
        }
        if (n < sizeof(buf)) {
            if (ferror(in)) ok = false;
            break;
        }
    }
    fflush(out);
    fclose(out);
    fclose(in);
    if (!ok) DeleteFileA(dst);
    return ok;
}

static bool ReplaceFileAtomic(const char* tmpPath, const char* dstPath) {
    if (!tmpPath || !dstPath) return false;
    char bakPath[280];
    _snprintf(bakPath, sizeof(bakPath) - 1u, "%s.bak", dstPath);
    bakPath[sizeof(bakPath) - 1u] = '\0';
    if (FileExists(dstPath)) {
        DeleteFileA(bakPath);
        MoveFileA(dstPath, bakPath);
    }
    if (MoveFileA(tmpPath, dstPath)) {
        return true;
    }
    // Fallback copia directa si MoveFile fallo entre dispositivos/rutas.
    if (CopyFileBinary(tmpPath, dstPath)) {
        DeleteFileA(tmpPath);
        return true;
    }
    if (FileExists(bakPath) && !FileExists(dstPath)) {
        MoveFileA(bakPath, dstPath);
    }
    return false;
}

static bool ReadTextFile(const char* path, char* buf, size_t cap) {
    if (!path || !buf || cap < 2u) return false;
    buf[0] = '\0';
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    const size_t n = fread(buf, 1, cap - 1u, f);
    buf[n] = '\0';
    fclose(f);
    return true;
}

static bool WriteTextFileSafe(const char* dstPath, const char* text) {
    if (!dstPath || !text) return false;
    char tmpPath[280];
    _snprintf(tmpPath, sizeof(tmpPath) - 1u, "%s.tmp", dstPath);
    tmpPath[sizeof(tmpPath) - 1u] = '\0';
    FILE* f = fopen(tmpPath, "wb");
    if (!f) return false;
    const size_t len = strlen(text);
    const bool ok = (len == 0u || fwrite(text, 1, len, f) == len);
    fflush(f);
    fclose(f);
    if (!ok) {
        DeleteFileA(tmpPath);
        return false;
    }
    return ReplaceFileAtomic(tmpPath, dstPath);
}

static int ParseLangValue(const char* val) {
    if (!val || !val[0]) return -1;
    if (LaunchIni_EqualsNoCase(val, "EN") || LaunchIni_EqualsNoCase(val, "0")) return ML_EN;
    if (LaunchIni_EqualsNoCase(val, "ES") || LaunchIni_EqualsNoCase(val, "1")) return ML_ES;
    if (LaunchIni_EqualsNoCase(val, "PT") || LaunchIni_EqualsNoCase(val, "2")) return ML_PT;
    if (LaunchIni_EqualsNoCase(val, "FR") || LaunchIni_EqualsNoCase(val, "3")) return ML_FR;
    if (LaunchIni_EqualsNoCase(val, "RU") || LaunchIni_EqualsNoCase(val, "4")) return ML_RU;
    if (LaunchIni_EqualsNoCase(val, "PL") || LaunchIni_EqualsNoCase(val, "5")) return ML_PL;
    if (LaunchIni_EqualsNoCase(val, "DE") || LaunchIni_EqualsNoCase(val, "6")) return ML_DE;
    return -1;
}

static const char* VariantFilename(int hackType) {
    switch (hackType) {
        case ANYLINK_HACK_ABADAVATAR:   return "AnyLink360_XeUnshackle.xex";
        case ANYLINK_HACK_PEERPRESSURE: return "AnyLink360_PeerPressure.xex";
        default:                        return "AnyLink360_RGH.xex";
    }
}

static const char* VariantManifestKey(int hackType) {
    switch (hackType) {
        case ANYLINK_HACK_ABADAVATAR:   return "xe";
        case ANYLINK_HACK_PEERPRESSURE: return "pp";
        default:                        return "rgh";
    }
}

static const char* VariantShaKey(int hackType) {
    switch (hackType) {
        case ANYLINK_HACK_ABADAVATAR:   return "sha256_xe";
        case ANYLINK_HACK_PEERPRESSURE: return "sha256_pp";
        default:                        return "sha256_rgh";
    }
}

static bool FindLocalVariantXex(int hackType, char* outPath, size_t cap) {
    if (outPath && cap > 0u) outPath[0] = '\0';
    const char* name = VariantFilename(hackType);
    static const char* const kDirs[] = {
        "game:",
        "game:\\payload",
        "game:\\plugins",
        "Usb0:",
        "Usb0:\\AnyLink360",
        "Hdd1:",
        "Hdd1:\\Apps\\AnyLink 360"
    };
    char cand[260];
    for (size_t i = 0; i < sizeof(kDirs) / sizeof(kDirs[0]); ++i) {
        _snprintf(cand, sizeof(cand) - 1u, "%s\\%s", kDirs[i], name);
        cand[sizeof(cand) - 1u] = '\0';
        if (FileExists(cand) && VerifyXex2Magic(cand)) {
            if (outPath && cap > 0u) {
                _snprintf(outPath, cap - 1u, "%s", cand);
                outPath[cap - 1u] = '\0';
            }
            return true;
        }
    }
    return false;
}

static bool FindLocalFirmwareDir(char* outDir, size_t cap) {
    if (outDir && cap > 0u) outDir[0] = '\0';
    static const char* const kDirs[] = {
        "game:\\firmware",
        "game:\\payload\\firmware",
        "Usb0:\\firmware",
        "Usb0:\\Apps\\AnyLink 360\\firmware",
        "Hdd1:\\Apps\\AnyLink 360\\firmware"
    };
    char probe[260];
    for (size_t i = 0; i < sizeof(kDirs) / sizeof(kDirs[0]); ++i) {
        _snprintf(probe, sizeof(probe) - 1u, "%s\\rtl8761bu_fw.bin", kDirs[i]);
        probe[sizeof(probe) - 1u] = '\0';
        if (FileExists(probe)) {
            if (outDir && cap > 0u) {
                _snprintf(outDir, cap - 1u, "%s", kDirs[i]);
                outDir[cap - 1u] = '\0';
            }
            return true;
        }
    }
    return false;
}

static bool ParseKeyValueLine(const char* text, const char* wantKey, char* outVal, size_t outCap) {
    if (!text || !wantKey || !outVal || outCap < 2u) return false;
    outVal[0] = '\0';
    const char* p = text;
    while (*p) {
        const char* nl = strchr(p, '\n');
        const size_t len = nl ? static_cast<size_t>(nl - p) : strlen(p);
        char line[256];
        LaunchIni_TrimCopy(p, len, line, sizeof(line));
        const char* eq = strchr(line, '=');
        if (eq) {
            char k[64];
            LaunchIni_TrimCopy(line, static_cast<size_t>(eq - line), k, sizeof(k));
            if (LaunchIni_EqualsNoCase(k, wantKey)) {
                LaunchIni_TrimCopy(eq + 1, strlen(eq + 1), outVal, outCap);
                return outVal[0] != '\0';
            }
        }
        if (!nl) break;
        p = nl + 1;
    }
    return false;
}

static unsigned long CopyLocalFirmwares(const char* srcDir, const char* dstDir) {
    if (!srcDir || !dstDir) return 0u;
    CreateDirectoryA(dstDir, NULL);
    if (_stricmp(srcDir, dstDir) == 0) {
        unsigned long existing = 0u;
        char pat[260];
        _snprintf(pat, sizeof(pat) - 1u, "%s\\*", dstDir);
        pat[sizeof(pat) - 1u] = '\0';
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA(pat, &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0u) ++existing;
            } while (FindNextFileA(h, &fd));
            FindClose(h);
        }
        return existing;
    }
    unsigned long copied = 0u;
    char pat[260];
    _snprintf(pat, sizeof(pat) - 1u, "%s\\*", srcDir);
    pat[sizeof(pat) - 1u] = '\0';
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0u;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0u) continue;
        const char* dot = strrchr(fd.cFileName, '.');
        if (!dot) continue;
        if (!LaunchIni_EqualsNoCase(dot, ".bin") &&
            !LaunchIni_EqualsNoCase(dot, ".hcd") &&
            !LaunchIni_EqualsNoCase(dot, ".sfi") &&
            !LaunchIni_EqualsNoCase(dot, ".ddc") &&
            !LaunchIni_EqualsNoCase(dot, ".bseq")) {
            continue;
        }
        char sp[260];
        char dp[260];
        _snprintf(sp, sizeof(sp) - 1u, "%s\\%s", srcDir, fd.cFileName);
        sp[sizeof(sp) - 1u] = '\0';
        _snprintf(dp, sizeof(dp) - 1u, "%s\\%s", dstDir, fd.cFileName);
        dp[sizeof(dp) - 1u] = '\0';
        if (CopyFileBinary(sp, dp)) ++copied;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return copied;
}

static void HttpsDownloadProgress(unsigned long long received, unsigned long long total, void* /*user*/) {
    unsigned long pct = 25u;
    if (total > 0ull) {
        const unsigned long long scaled = (received * 30ull) / total;
        pct = 25u + static_cast<unsigned long>(scaled > 30ull ? 30ull : scaled);
    }
    SetSnap(ANYLINK_INSTALL_WORKING, pct, NULL, NULL);
}

static DWORD WINAPI InstallerWorkerThread(LPVOID /*param*/) {
    __try {
        EnsureAllDriveLinks();
        const AnyLinkInstallerOptions opts = g_opts;
        const char* driveRoot = (opts.driveMode == ANYLINK_DRIVE_USB0) ? "Usb0:" : "Hdd1:";
        const char* dlPrefix  = (opts.driveMode == ANYLINK_DRIVE_USB0) ? "Usb:" : "Hdd:";

        if (!DriveWritable(driveRoot)) {
            if (opts.driveMode == ANYLINK_DRIVE_HDD1 && DriveWritable("Usb0:")) {
                driveRoot = "Usb0:";
                dlPrefix  = "Usb:";
            } else {
                SetSnapFmt(ANYLINK_INSTALL_ERROR, 0u, "ERROR",
                           "Storage %s is not available or not writable.", driveRoot);
                InterlockedExchange(&g_busy, 0);
                return 0;
            }
        }

        // 1) Preparar carpetas canonicas
        SetSnap(ANYLINK_INSTALL_WORKING, 10u, "1/5 Directories", "Creating AnyLink 360 folders...");
        char appsRoot[260], appsDir[260], fwDir[260], mgrDir[260], ppDir[260];
        _snprintf(appsRoot, sizeof(appsRoot) - 1u, "%s\\Apps", driveRoot); appsRoot[sizeof(appsRoot) - 1u] = '\0';
        _snprintf(appsDir,  sizeof(appsDir)  - 1u, "%s\\Apps\\AnyLink 360", driveRoot); appsDir[sizeof(appsDir) - 1u] = '\0';
        _snprintf(fwDir,    sizeof(fwDir)    - 1u, "%s\\Apps\\AnyLink 360\\firmware", driveRoot); fwDir[sizeof(fwDir) - 1u] = '\0';
        _snprintf(mgrDir,   sizeof(mgrDir)   - 1u, "%s\\Apps\\AnyLink 360 Manager", driveRoot); mgrDir[sizeof(mgrDir) - 1u] = '\0';
        _snprintf(ppDir,    sizeof(ppDir)    - 1u, "%s\\PeerPressure", driveRoot); ppDir[sizeof(ppDir) - 1u] = '\0';
        CreateDirectoryA(appsRoot, NULL);
        CreateDirectoryA(appsDir, NULL);
        CreateDirectoryA(fwDir, NULL);
        CreateDirectoryA(mgrDir, NULL);
        if (opts.hackType == ANYLINK_HACK_PEERPRESSURE) {
            CreateDirectoryA(ppDir, NULL);
        }

        // Destino canonico del plugin XEX
        char pluginDest[260];
        char dlPluginValue[260];
        if (opts.hackType == ANYLINK_HACK_PEERPRESSURE) {
            _snprintf(pluginDest, sizeof(pluginDest) - 1u, "%s\\PeerPressure\\AnyLink360.xex", driveRoot);
            _snprintf(dlPluginValue, sizeof(dlPluginValue) - 1u, "%s\\PeerPressure\\AnyLink360.xex", dlPrefix);
        } else {
            _snprintf(pluginDest, sizeof(pluginDest) - 1u, "%s\\AnyLink360.xex", driveRoot);
            _snprintf(dlPluginValue, sizeof(dlPluginValue) - 1u, "%s\\AnyLink360.xex", dlPrefix);
        }
        pluginDest[sizeof(pluginDest) - 1u] = '\0';
        dlPluginValue[sizeof(dlPluginValue) - 1u] = '\0';

        // 2) Obtener e instalar el plugin XEX (Online SHA-256 o Local offline)
        static char s_manifest[4096];
        s_manifest[0] = '\0';
        char tmpPlugin[280];
        _snprintf(tmpPlugin, sizeof(tmpPlugin) - 1u, "%s.tmp", pluginDest);
        tmpPlugin[sizeof(tmpPlugin) - 1u] = '\0';

        if (opts.sourceMode == ANYLINK_SRC_LOCAL) {
            SetSnap(ANYLINK_INSTALL_WORKING, 25u, "2/5 Plugin (Local)", "Copying local plugin XEX...");
            char localSrc[260];
            if (!FindLocalVariantXex(opts.hackType, localSrc, sizeof(localSrc))) {
                SetSnapFmt(ANYLINK_INSTALL_ERROR, 25u, "ERROR",
                           "Local file %s not found. Switch Source to GitHub (Online) or place it next to Manager.",
                           VariantFilename(opts.hackType));
                InterlockedExchange(&g_busy, 0);
                return 0;
            }
            if (!CopyFileBinary(localSrc, tmpPlugin) || !VerifyXex2Magic(tmpPlugin)) {
                DeleteFileA(tmpPlugin);
                SetSnap(ANYLINK_INSTALL_ERROR, 25u, "ERROR", "Failed copying local plugin XEX.");
                InterlockedExchange(&g_busy, 0);
                return 0;
            }
            if (!ReplaceFileAtomic(tmpPlugin, pluginDest)) {
                SetSnapFmt(ANYLINK_INSTALL_ERROR, 50u, "ERROR", "Failed writing %s", pluginDest);
                InterlockedExchange(&g_busy, 0);
                return 0;
            }
            ManagerLog("[INSTALLER] Local plugin copied: %s -> %s", localSrc, pluginDest);
        } else {
            SetSnap(ANYLINK_INSTALL_WORKING, 20u, "2/5 Plugin (GitHub)", "Downloading update.txt from GitHub...");
            size_t mLen = 0u;
            char err[256];
            err[0] = '\0';
            if (!AnyLinkHttpsGet(ANYLINK_INSTALL_RELEASE_BASE "update.txt",
                                 s_manifest, sizeof(s_manifest), &mLen,
                                 NULL, sizeof(s_manifest) - 1u,
                                 NULL, 0u, NULL, NULL, err, sizeof(err))) {
                SetSnapFmt(ANYLINK_INSTALL_ERROR, 20u, "ERROR",
                           "GitHub download failed: %s (check internet or use Local mode).",
                           err[0] ? err : "network error");
                InterlockedExchange(&g_busy, 0);
                return 0;
            }
            char xexName[96];
            char expectedSha[80];
            if (!ParseKeyValueLine(s_manifest, VariantManifestKey(opts.hackType), xexName, sizeof(xexName)) ||
                !ParseKeyValueLine(s_manifest, VariantShaKey(opts.hackType), expectedSha, sizeof(expectedSha))) {
                SetSnap(ANYLINK_INSTALL_ERROR, 22u, "ERROR", "Invalid update.txt manifest.");
                InterlockedExchange(&g_busy, 0);
                return 0;
            }

            char url[320];
            _snprintf(url, sizeof(url) - 1u, "%s%s", ANYLINK_INSTALL_RELEASE_BASE, xexName);
            url[sizeof(url) - 1u] = '\0';
            SetSnapFmt(ANYLINK_INSTALL_WORKING, 25u, "2/5 Plugin (GitHub)", "Downloading %s...", xexName);
            FILE* fOut = fopen(tmpPlugin, "wb");
            if (!fOut) {
                SetSnapFmt(ANYLINK_INSTALL_ERROR, 25u, "ERROR", "Cannot create %s", tmpPlugin);
                InterlockedExchange(&g_busy, 0);
                return 0;
            }
            char gotSha[80];
            gotSha[0] = '\0';
            const bool dlOk = AnyLinkHttpsGet(url, NULL, 0u, NULL, fOut, 32ull * 1024ull * 1024ull,
                                              gotSha, sizeof(gotSha), HttpsDownloadProgress, NULL,
                                              err, sizeof(err));
            fflush(fOut);
            fclose(fOut);
            if (!dlOk) {
                DeleteFileA(tmpPlugin);
                SetSnapFmt(ANYLINK_INSTALL_ERROR, 35u, "ERROR", "Download failed: %s",
                           err[0] ? err : "HTTPS error");
                InterlockedExchange(&g_busy, 0);
                return 0;
            }
            SetSnap(ANYLINK_INSTALL_WORKING, 56u, "2/5 Verifying SHA-256", "Verifying plugin integrity...");
            if (!LaunchIni_EqualsNoCase(gotSha, expectedSha) || !VerifyXex2Magic(tmpPlugin)) {
                DeleteFileA(tmpPlugin);
                SetSnap(ANYLINK_INSTALL_ERROR, 56u, "ERROR", "SHA-256 / XEX2 verification failed.");
                InterlockedExchange(&g_busy, 0);
                return 0;
            }
            if (!ReplaceFileAtomic(tmpPlugin, pluginDest)) {
                DeleteFileA(tmpPlugin);
                SetSnapFmt(ANYLINK_INSTALL_ERROR, 58u, "ERROR", "Failed installing %s", pluginDest);
                InterlockedExchange(&g_busy, 0);
                return 0;
            }
            ManagerLog("[INSTALLER] GitHub plugin installed: %s -> %s (sha256 OK)", xexName, pluginDest);
        }

        // 3) Actualizar launch.ini o pploader.ini (con backup .bak)
        SetSnap(ANYLINK_INSTALL_WORKING, 62u, "3/5 DashLaunch", "Updating launch.ini / pploader.ini...");
        char iniPath[260];
        bool usbFallbackNote = false;
        if (opts.hackType == ANYLINK_HACK_PEERPRESSURE) {
            _snprintf(iniPath, sizeof(iniPath) - 1u, "%s\\PeerPressure\\pploader.ini", driveRoot);
        } else if (opts.hackType == ANYLINK_HACK_ABADAVATAR) {
            if (DriveWritable("Usb0:")) {
                _snprintf(iniPath, sizeof(iniPath) - 1u, "Usb0:\\launch.ini");
            } else {
                _snprintf(iniPath, sizeof(iniPath) - 1u, "%s\\launch.ini", driveRoot);
                usbFallbackNote = true;
            }
        } else {
            _snprintf(iniPath, sizeof(iniPath) - 1u, "%s\\launch.ini", driveRoot);
        }
        iniPath[sizeof(iniPath) - 1u] = '\0';

        static char s_iniIn[16384];
        static char s_iniOut[18432];
        s_iniIn[0] = '\0';
        s_iniOut[0] = '\0';
        ReadTextFile(iniPath, s_iniIn, sizeof(s_iniIn));

        int chosenSlot = 0;
        int conflictsRemoved = 0;
        bool iniOk = false;
        if (opts.hackType == ANYLINK_HACK_PEERPRESSURE) {
            iniOk = PpLoaderIni_Edit(s_iniIn, dlPluginValue, opts.removeConflicts,
                                     s_iniOut, sizeof(s_iniOut), &conflictsRemoved);
        } else {
            iniOk = LaunchIni_Edit(s_iniIn, dlPluginValue, opts.pluginSlot, opts.removeConflicts,
                                   s_iniOut, sizeof(s_iniOut), &chosenSlot, &conflictsRemoved);
        }
        if (!iniOk) {
            SetSnap(ANYLINK_INSTALL_ERROR, 64u, "ERROR",
                    "All 5 DashLaunch slots are occupied. Select a specific slot (plugin1..5) and retry.");
            InterlockedExchange(&g_busy, 0);
            return 0;
        }
        if (!WriteTextFileSafe(iniPath, s_iniOut)) {
            SetSnapFmt(ANYLINK_INSTALL_ERROR, 65u, "ERROR", "Could not write %s", iniPath);
            InterlockedExchange(&g_busy, 0);
            return 0;
        }
        ManagerLog("[INSTALLER] Config updated: %s (slot=%d conflictsRemoved=%d value=%s)",
                   iniPath, chosenSlot, conflictsRemoved, dlPluginValue);

        // 4) Instalar pack de 60 firmwares Bluetooth (opcional)
        unsigned long fwCount = 0u;
        if (opts.installBtFirmware) {
            SetSnap(ANYLINK_INSTALL_WORKING, 70u, "4/5 Bluetooth Firmware", "Installing Bluetooth adapter firmwares...");
            char localFw[260];
            if (opts.sourceMode == ANYLINK_SRC_LOCAL && FindLocalFirmwareDir(localFw, sizeof(localFw))) {
                fwCount = CopyLocalFirmwares(localFw, fwDir);
                ManagerLog("[INSTALLER] Copied %lu local firmware files into %s", fwCount, fwDir);
            } else {
                if (AnyLinkFirmware_Start(pluginDest)) {
                    for (int wait = 0; wait < 1200; ++wait) {
                        Sleep(100);
                        AnyLinkFirmwareSnapshot fs;
                        AnyLinkFirmware_GetSnapshot(fs);
                        const unsigned long pct = 70u + (fs.progress * 20u) / 100u;
                        SetSnap(ANYLINK_INSTALL_WORKING, pct > 90u ? 90u : pct,
                                "4/5 Bluetooth Firmware", fs.message[0] ? fs.message : "Downloading firmware pack...");
                        if (!AnyLinkFirmware_IsBusy()) {
                            fwCount = fs.fileCount;
                            break;
                        }
                    }
                }
            }
        }

        // 5) Limpiar restos de versiones antiguas de AnyLink (boot.lock, etc.),
        //    copiar/actualizar Manager a Hdd1:\Apps\AnyLink 360 Manager\default.xex
        //    y guardar config.ini con idioma + setup_done=1 + usb_eth_enabled.
        SetSnap(ANYLINK_INSTALL_WORKING, 92u, "5/5 Finalizing", "Replacing old files and saving config.ini...");
        {
            char bootLock[260];
            _snprintf(bootLock, sizeof(bootLock) - 1u, "%s\\boot.lock", appsDir);
            bootLock[sizeof(bootLock) - 1u] = '\0';
            DeleteFileA(bootLock);
            DeleteFileA("Hdd1:\\Apps\\AnyLink 360\\boot.lock");
            DeleteFileA("Usb0:\\Apps\\AnyLink 360\\boot.lock");
        }
        char curMgrPath[260];
        curMgrPath[0] = '\0';
        char dstMgrPath[260];
        _snprintf(dstMgrPath, sizeof(dstMgrPath) - 1u, "%s\\default.xex", mgrDir);
        dstMgrPath[sizeof(dstMgrPath) - 1u] = '\0';
        if (AnyLinkUpdate_GetManagerPath(curMgrPath, sizeof(curMgrPath)) && curMgrPath[0] != '\0') {
            if (IsSafeStandaloneXexToAutoDelete(curMgrPath, dstMgrPath) && FileExists(curMgrPath)) {
                char tmpMgr[280];
                _snprintf(tmpMgr, sizeof(tmpMgr) - 1u, "%s.tmp", dstMgrPath);
                tmpMgr[sizeof(tmpMgr) - 1u] = '\0';
                if (CopyFileBinary(curMgrPath, tmpMgr) && VerifyXex2Magic(tmpMgr)) {
                    ReplaceFileAtomic(tmpMgr, dstMgrPath);
                } else {
                    DeleteFileA(tmpMgr);
                }
            }
        }

        // Instalar portadas Aurora (GC/BK/GL), nxeart y xw.presets automaticamente
        // (desde archivos locales junto al Manager o descargando AnyLink360_assets.pack
        // si el usuario descargo solo AnyLink360_Manager.xex).
        EnsureAndInstallManagerAssets(driveRoot, appsDir, mgrDir, curMgrPath, s_manifest,
                                      opts.sourceMode != ANYLINK_SRC_LOCAL ||
                                      XNetGetEthernetLinkStatus() != 0);

        // Si el usuario abrio un AnyLink360_Manager.xex suelto (fuera de Apps\AnyLink 360 Manager\),
        // eliminarlo automaticamente al terminar (con respaldo al abrir el Manager definitivo)
        // para que no queden dos copias y evitar confusiones.
        AutoDeleteStandaloneInstallerXex(curMgrPath, dstMgrPath, appsDir);

        AnyLinkInstaller_SaveConfigPrefs(opts.lang, true, opts.enableUsbEth ? 1 : 0, driveRoot);

        EnsureLock();
        EnterCriticalSection(&g_lock);
        g_snap.chosenSlot = chosenSlot;
        g_snap.conflictsRemoved = conflictsRemoved;
        g_snap.firmwareCount = fwCount;
        _snprintf(g_snap.pluginDest, sizeof(g_snap.pluginDest) - 1u, "%s", pluginDest);
        g_snap.pluginDest[sizeof(g_snap.pluginDest) - 1u] = '\0';
        _snprintf(g_snap.iniDest, sizeof(g_snap.iniDest) - 1u, "%s", iniPath);
        g_snap.iniDest[sizeof(g_snap.iniDest) - 1u] = '\0';
        LeaveCriticalSection(&g_lock);

        if (usbFallbackNote) {
            SetSnapFmt(ANYLINK_INSTALL_DONE_REBOOT, 100u, "DONE",
                       "Installed! Note: Usb0: was not writable so launch.ini was saved to %s. Reboot your Xbox 360.",
                       iniPath);
        } else if (opts.hackType == ANYLINK_HACK_PEERPRESSURE) {
            SetSnapFmt(ANYLINK_INSTALL_DONE_REBOOT, 100u, "DONE",
                       "Installed to %s and %s (%lu BT firmwares). Press [A] to reboot.",
                       pluginDest, iniPath, fwCount);
        } else {
            SetSnapFmt(ANYLINK_INSTALL_DONE_REBOOT, 100u, "DONE",
                       "Installed to %s (plugin%d in %s, %lu BT firmwares). Press [A] to reboot.",
                       pluginDest, chosenSlot, iniPath, fwCount);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        SetSnapFmt(ANYLINK_INSTALL_ERROR, 0u, "ERROR",
                   "Installer exception 0x%08X", static_cast<unsigned>(GetExceptionCode()));
    }
    InterlockedExchange(&g_busy, 0);
    return 0;
}

static bool ModuleLoaded(const char* name) {
    HANDLE h = NULL;
    return (XexGetModuleHandle(name, &h) == 0 && h != NULL);
}

static DWORD WINAPI StartupUpdateCheckThread(LPVOID /*param*/) {
    __try {
        if (XNetGetEthernetLinkStatus() == 0) {
            EnsureLock();
            EnterCriticalSection(&g_lock);
            g_startupUpd.state = ANYLINK_STARTUP_UPD_OFFLINE;
            LeaveCriticalSection(&g_lock);
            InterlockedExchange(&g_startupUpdBusy, 0);
            return 0;
        }
        static char manifest[4096];
        size_t mLen = 0u;
        char err[192];
        err[0] = '\0';
        if (!AnyLinkHttpsGet(ANYLINK_INSTALL_RELEASE_BASE "update.txt",
                             manifest, sizeof(manifest), &mLen,
                             NULL, sizeof(manifest) - 1u,
                             NULL, 0u, NULL, NULL, err, sizeof(err))) {
            EnsureLock();
            EnterCriticalSection(&g_lock);
            g_startupUpd.state = ANYLINK_STARTUP_UPD_OFFLINE;
            LeaveCriticalSection(&g_lock);
            InterlockedExchange(&g_startupUpdBusy, 0);
            return 0;
        }
        char verStr[32];
        verStr[0] = '\0';
        ParseKeyValueLine(manifest, "version", verStr, sizeof(verStr));
        char buildStr[40];
        buildStr[0] = '\0';
        ParseKeyValueLine(manifest, "build", buildStr, sizeof(buildStr));
        const unsigned long remoteVer = LaunchIni_ParseSemVer(verStr);
        const bool newerVersion = LaunchIni_IsNewerVersion(
            remoteVer, ANYLINK_RELEASE_VERSION,
            g_startupPluginActive, g_startupPluginVersion);
        const bool sameVersionNewRevision = LaunchIni_IsSameVersionNewRevision(
            remoteVer, ANYLINK_RELEASE_VERSION, buildStr, ANYLINK_BUILD_ID);
        const bool isNewer = newerVersion || sameVersionNewRevision;

        EnsureLock();
        EnterCriticalSection(&g_lock);
        g_startupUpd.remoteVersion = remoteVer;
        _snprintf(g_startupUpd.remoteVersionText, sizeof(g_startupUpd.remoteVersionText) - 1u, "%s",
                  verStr[0] ? verStr : "?");
        g_startupUpd.remoteVersionText[sizeof(g_startupUpd.remoteVersionText) - 1u] = '\0';
        _snprintf(g_startupUpd.remoteBuildText, sizeof(g_startupUpd.remoteBuildText) - 1u, "%s",
                  buildStr[0] ? buildStr : "?");
        g_startupUpd.remoteBuildText[sizeof(g_startupUpd.remoteBuildText) - 1u] = '\0';
        g_startupUpd.state = isNewer ? ANYLINK_STARTUP_UPD_AVAILABLE : ANYLINK_STARTUP_UPD_UP_TO_DATE;
        LeaveCriticalSection(&g_lock);
        ManagerLog("[INSTALLER] Startup update check: local=%s build=%s remote=%s build=%s "
                   "newer=%d sameVersionNewRevision=%d",
                   ANYLINK_RELEASE_VERSION_STR, ANYLINK_BUILD_ID,
                   verStr[0] ? verStr : "?", buildStr[0] ? buildStr : "?",
                   isNewer ? 1 : 0, sameVersionNewRevision ? 1 : 0);

        // Auto-reparar portadas Aurora / nxeart en segundo plano si faltan o
        // tienen el formato DXT1 antiguo (v5.1 inicial), y sincronizar GameData.
        if (InterlockedCompareExchange(&g_busy, 0, 0) == 0) {
            char selfPath[260];
            selfPath[0] = '\0';
            AnyLinkUpdate_GetManagerPath(selfPath, sizeof(selfPath));
            const char* bgRoot = "Hdd1:";
            if (_strnicmp(selfPath, "Usb0:", 5u) == 0) bgRoot = "Usb0:";
            else if (!DriveWritable("Hdd1:") && DriveWritable("Usb0:")) bgRoot = "Usb0:";
            if (DriveWritable(bgRoot)) {
                char bgApps[260], bgMgr[260];
                _snprintf(bgApps, sizeof(bgApps) - 1u, "%s\\Apps\\AnyLink 360", bgRoot);
                _snprintf(bgMgr,  sizeof(bgMgr)  - 1u, "%s\\Apps\\AnyLink 360 Manager", bgRoot);
                bgApps[sizeof(bgApps) - 1u] = '\0';
                bgMgr[sizeof(bgMgr) - 1u] = '\0';
                if (FileExists(bgMgr) || GetFileAttributesA(bgMgr) != 0xFFFFFFFFu) {
                    EnsureAndInstallManagerAssets(bgRoot, bgApps, bgMgr, NULL, manifest, true, false);
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        EnsureLock();
        EnterCriticalSection(&g_lock);
        g_startupUpd.state = ANYLINK_STARTUP_UPD_OFFLINE;
        LeaveCriticalSection(&g_lock);
    }
    InterlockedExchange(&g_startupUpdBusy, 0);
    return 0;
}

} // namespace

void AnyLinkInstaller_Init() {
    EnsureLock();
    EnterCriticalSection(&g_lock);
    memset(&g_snap, 0, sizeof(g_snap));
    g_snap.state = ANYLINK_INSTALL_IDLE;
    memset(&g_startupUpd, 0, sizeof(g_startupUpd));
    g_startupUpd.state = ANYLINK_STARTUP_UPD_IDLE;
    _snprintf(g_startupUpd.currentVersionText, sizeof(g_startupUpd.currentVersionText) - 1u, "%s",
              ANYLINK_RELEASE_VERSION_STR);
    g_startupUpd.currentVersionText[sizeof(g_startupUpd.currentVersionText) - 1u] = '\0';
    _snprintf(g_startupUpd.currentBuildText, sizeof(g_startupUpd.currentBuildText) - 1u, "%s",
              ANYLINK_BUILD_ID);
    g_startupUpd.currentBuildText[sizeof(g_startupUpd.currentBuildText) - 1u] = '\0';
    LeaveCriticalSection(&g_lock);
}

bool AnyLinkInstaller_IsBusy() {
    return InterlockedCompareExchange(&g_busy, 0, 0) != 0;
}

void AnyLinkInstaller_GetSnapshot(AnyLinkInstallerSnapshot& out) {
    EnsureLock();
    EnterCriticalSection(&g_lock);
    out = g_snap;
    LeaveCriticalSection(&g_lock);
}

bool AnyLinkInstaller_CheckFirstRunNeeded(bool pluginActive, int* outSavedLang) {
    if (outSavedLang) *outSavedLang = -1;
    EnsureAllDriveLinks();
    CleanupDeferredStandaloneInstallerXex();

    static const char* const kCfgPaths[] = {
        "Hdd1:\\Apps\\AnyLink 360\\config.ini",
        "Usb0:\\Apps\\AnyLink 360\\config.ini",
        "IntMu:\\Apps\\AnyLink 360\\config.ini",
        "game:\\config.ini"
    };

    bool setupDone = false;
    char buf[4096];
    for (size_t i = 0; i < sizeof(kCfgPaths) / sizeof(kCfgPaths[0]); ++i) {
        if (!ReadTextFile(kCfgPaths[i], buf, sizeof(buf))) continue;
        char val[64];
        if (outSavedLang && *outSavedLang < 0 &&
            ParseKeyValueLine(buf, "language", val, sizeof(val))) {
            const int parsed = ParseLangValue(val);
            if (parsed >= 0 && parsed < ML_COUNT) *outSavedLang = parsed;
        }
        if (ParseKeyValueLine(buf, "setup_done", val, sizeof(val))) {
            if (strcmp(val, "1") == 0 || LaunchIni_EqualsNoCase(val, "true")) {
                setupDone = true;
            }
        }
    }
    return (!pluginActive && !setupDone);
}

bool AnyLinkInstaller_SaveConfigPrefs(int lang, bool setupDone, int usbEthEnabled, const char* driveRoot) {
    EnsureAllDriveLinks();
    const char* root = (driveRoot && driveRoot[0]) ? driveRoot : (DriveWritable("Hdd1:") ? "Hdd1:" : "Usb0:");
    char appsRoot[260], appsDir[260], cfgPath[260];
    _snprintf(appsRoot, sizeof(appsRoot) - 1u, "%s\\Apps", root); appsRoot[sizeof(appsRoot) - 1u] = '\0';
    _snprintf(appsDir,  sizeof(appsDir)  - 1u, "%s\\Apps\\AnyLink 360", root); appsDir[sizeof(appsDir) - 1u] = '\0';
    _snprintf(cfgPath,  sizeof(cfgPath)  - 1u, "%s\\config.ini", appsDir); cfgPath[sizeof(cfgPath) - 1u] = '\0';
    CreateDirectoryA(appsRoot, NULL);
    CreateDirectoryA(appsDir, NULL);

    static char s_in[8192];
    static char s_out[8192];
    s_in[0] = '\0';
    s_out[0] = '\0';
    ReadTextFile(cfgPath, s_in, sizeof(s_in));

    size_t pos = 0u;
    bool wroteLang = false;
    bool wroteSetup = false;
    bool wroteEth = false;
    const char* langCode = MLangCode(lang);

    if (s_in[0] != '\0') {
        const char* p = s_in;
        while (*p) {
            const char* nl = strchr(p, '\n');
            const size_t rawLen = nl ? static_cast<size_t>(nl - p) : strlen(p);
            size_t cleanLen = rawLen;
            if (cleanLen > 0u && p[cleanLen - 1u] == '\r') --cleanLen;
            char trimmed[256];
            LaunchIni_TrimCopy(p, cleanLen, trimmed, sizeof(trimmed));
            const char* eq = strchr(trimmed, '=');
            char key[64];
            key[0] = '\0';
            if (eq) LaunchIni_TrimCopy(trimmed, static_cast<size_t>(eq - trimmed), key, sizeof(key));

            if (LaunchIni_EqualsNoCase(key, "language")) {
                if (!wroteLang) {
                    char line[64];
                    _snprintf(line, sizeof(line) - 1u, "language=%s\r\n", langCode);
                    line[sizeof(line) - 1u] = '\0';
                    LaunchIni_AppendStr(s_out, sizeof(s_out), pos, line);
                    wroteLang = true;
                }
            } else if (LaunchIni_EqualsNoCase(key, "setup_done")) {
                if (!wroteSetup) {
                    LaunchIni_AppendStr(s_out, sizeof(s_out), pos, setupDone ? "setup_done=1\r\n" : "setup_done=0\r\n");
                    wroteSetup = true;
                }
            } else if (usbEthEnabled >= 0 && LaunchIni_EqualsNoCase(key, "usb_eth_enabled")) {
                if (!wroteEth) {
                    LaunchIni_AppendStr(s_out, sizeof(s_out), pos, usbEthEnabled ? "usb_eth_enabled=1\r\n" : "usb_eth_enabled=0\r\n");
                    wroteEth = true;
                }
            } else if (cleanLen > 0u) {
                LaunchIni_Append(s_out, sizeof(s_out), pos, p, cleanLen);
                LaunchIni_AppendStr(s_out, sizeof(s_out), pos, "\r\n");
            }
            if (!nl) break;
            p = nl + 1;
        }
    }

    if (!wroteLang) {
        char line[64];
        _snprintf(line, sizeof(line) - 1u, "language=%s\r\n", langCode);
        line[sizeof(line) - 1u] = '\0';
        LaunchIni_AppendStr(s_out, sizeof(s_out), pos, line);
    }
    if (!wroteSetup && setupDone) {
        LaunchIni_AppendStr(s_out, sizeof(s_out), pos, "setup_done=1\r\n");
    }
    if (!wroteEth && usbEthEnabled >= 0) {
        LaunchIni_AppendStr(s_out, sizeof(s_out), pos, usbEthEnabled ? "usb_eth_enabled=1\r\n" : "usb_eth_enabled=0\r\n");
    }
    return WriteTextFileSafe(cfgPath, s_out);
}

int AnyLinkInstaller_DetectHack(unsigned long activePluginVariant, bool* outHighConfidence) {
    EnsureAllDriveLinks();
    HackDetectSignals sig;
    memset(&sig, 0, sizeof(sig));
    sig.activePluginVariant = activePluginVariant;
    sig.modulePploaderLoaded = ModuleLoaded("pploader.xex");
    sig.moduleXeUnshackleLoaded = ModuleLoaded("XeUnshackle.xex");
    sig.filePpLoaderExists =
        FileExists("Hdd1:\\PeerPressure\\pploader.ini") ||
        FileExists("Hdd1:\\PeerPressure\\pploader.xex") ||
        FileExists("Usb0:\\PeerPressure\\pploader.ini");
    sig.fileXeUnshackleOnUsb =
        FileExists("Usb0:\\XeUnshackle.xex") ||
        DirExists("Usb0:\\BadUpdatePayload") ||
        DirExists("Usb0:\\ABadAvatar") ||
        FileExists("Usb0:\\BadUpdatePayload\\XeUnshackle.xex");
    sig.fileUsbLaunchIniExists = FileExists("Usb0:\\launch.ini");
    sig.fileHddLaunchIniExists = FileExists("Hdd1:\\launch.ini");
    return LaunchIni_DetectHackFromSignals(sig, outHighConfidence);
}

void AnyLinkInstaller_ScanEnvironment(int hackType, int driveMode, unsigned long activePluginVariant, AnyLinkInstallerEnv& out) {
    memset(&out, 0, sizeof(out));
    for (int i = 0; i < 5; ++i) out.slots.slots[i].isEmpty = true;
    EnsureAllDriveLinks();

    out.detectedHack = AnyLinkInstaller_DetectHack(activePluginVariant, &out.detectedHackConfident);
    out.hddAvailable = DriveWritable("Hdd1:");
    out.usbAvailable = DriveWritable("Usb0:");
    out.localRghFound = FindLocalVariantXex(ANYLINK_HACK_RGH, NULL, 0u);
    out.localXeFound  = FindLocalVariantXex(ANYLINK_HACK_ABADAVATAR, NULL, 0u);
    out.localPpFound  = FindLocalVariantXex(ANYLINK_HACK_PEERPRESSURE, NULL, 0u);
    out.localFwFound  = FindLocalFirmwareDir(NULL, 0u);

    // Detectar versiones anteriores de AnyLink instaladas en consola.
    static const char* const kOldPaths[] = {
        "Hdd1:\\AnyLink360.xex",
        "Hdd1:\\PeerPressure\\AnyLink360.xex",
        "Usb0:\\AnyLink360.xex",
        "Hdd1:\\Plugins\\AnyLink360.xex"
    };
    for (size_t i = 0; i < sizeof(kOldPaths) / sizeof(kOldPaths[0]); ++i) {
        if (FileExists(kOldPaths[i])) {
            out.oldAnyLinkFound = true;
            _snprintf(out.oldAnyLinkPath, sizeof(out.oldAnyLinkPath) - 1u, "%s", kOldPaths[i]);
            out.oldAnyLinkPath[sizeof(out.oldAnyLinkPath) - 1u] = '\0';
            break;
        }
    }

    const char* driveRoot = (driveMode == ANYLINK_DRIVE_USB0 || !out.hddAvailable) ? "Usb0:" : "Hdd1:";
    if (hackType == ANYLINK_HACK_PEERPRESSURE) {
        _snprintf(out.iniPath, sizeof(out.iniPath) - 1u, "%s\\PeerPressure\\pploader.ini", driveRoot);
    } else if (hackType == ANYLINK_HACK_ABADAVATAR) {
        _snprintf(out.iniPath, sizeof(out.iniPath) - 1u, "%s\\launch.ini",
                  out.usbAvailable ? "Usb0:" : driveRoot);
    } else {
        _snprintf(out.iniPath, sizeof(out.iniPath) - 1u, "%s\\launch.ini", driveRoot);
    }
    out.iniPath[sizeof(out.iniPath) - 1u] = '\0';

    static char s_scanBuf[16384];
    if (ReadTextFile(out.iniPath, s_scanBuf, sizeof(s_scanBuf))) {
        if (hackType == ANYLINK_HACK_PEERPRESSURE) {
            out.slots.fileFound = true;
            int lines = 0;
            const char* p = s_scanBuf;
            while (*p) {
                const char* nl = strchr(p, '\n');
                const size_t len = nl ? static_cast<size_t>(nl - p) : strlen(p);
                char tr[128];
                LaunchIni_TrimCopy(p, len, tr, sizeof(tr));
                if (tr[0] != '\0') {
                    ++lines;
                    if (LaunchIni_IsConflictingPlugin(tr)) ++out.totalConflicts;
                }
                if (!nl) break;
                p = nl + 1;
            }
            out.pploaderLineCount = lines;
        } else {
            LaunchIni_ParseSlots(s_scanBuf, out.slots);
            for (int i = 0; i < 5; ++i) {
                if (out.slots.slots[i].isConflict) ++out.totalConflicts;
            }
        }
    }
}

void AnyLinkInstaller_StartStartupUpdateCheck(bool pluginActive, unsigned long pluginVersion) {
    if (InterlockedCompareExchange(&g_startupUpdBusy, 1, 0) != 0) return;
    g_startupPluginActive = pluginActive;
    g_startupPluginVersion = pluginVersion;
    EnsureLock();
    EnterCriticalSection(&g_lock);
    g_startupUpd.state = ANYLINK_STARTUP_UPD_CHECKING;
    g_startupUpd.dismissed = false;
    LeaveCriticalSection(&g_lock);

    DWORD tid = 0u;
    HANDLE h = CreateThread(NULL, 256u * 1024u, StartupUpdateCheckThread, NULL, 0u, &tid);
    if (!h) {
        InterlockedExchange(&g_startupUpdBusy, 0);
        EnsureLock();
        EnterCriticalSection(&g_lock);
        g_startupUpd.state = ANYLINK_STARTUP_UPD_OFFLINE;
        LeaveCriticalSection(&g_lock);
        return;
    }
    CloseHandle(h);
}

void AnyLinkInstaller_GetStartupUpdate(AnyLinkStartupUpdateInfo& out) {
    EnsureLock();
    EnterCriticalSection(&g_lock);
    out = g_startupUpd;
    LeaveCriticalSection(&g_lock);
}

void AnyLinkInstaller_DismissStartupUpdate() {
    EnsureLock();
    EnterCriticalSection(&g_lock);
    g_startupUpd.dismissed = true;
    LeaveCriticalSection(&g_lock);
}

bool AnyLinkInstaller_CleanConflictsOnly(int hackType, int driveMode,
                                         int* outRemoved, char* outIniPath, size_t iniCap) {
    if (outRemoved) *outRemoved = 0;
    if (outIniPath && iniCap > 0u) outIniPath[0] = '\0';
    EnsureAllDriveLinks();

    const bool hddOk = DriveWritable("Hdd1:");
    const bool usbOk = DriveWritable("Usb0:");
    const char* driveRoot = (driveMode == ANYLINK_DRIVE_USB0 || !hddOk) ? "Usb0:" : "Hdd1:";
    char iniPath[260];
    if (hackType == ANYLINK_HACK_PEERPRESSURE) {
        _snprintf(iniPath, sizeof(iniPath) - 1u, "%s\\PeerPressure\\pploader.ini", driveRoot);
    } else if (hackType == ANYLINK_HACK_ABADAVATAR) {
        _snprintf(iniPath, sizeof(iniPath) - 1u, "%s\\launch.ini", usbOk ? "Usb0:" : driveRoot);
    } else {
        _snprintf(iniPath, sizeof(iniPath) - 1u, "%s\\launch.ini", driveRoot);
    }
    iniPath[sizeof(iniPath) - 1u] = '\0';
    if (outIniPath && iniCap > 0u) {
        _snprintf(outIniPath, iniCap - 1u, "%s", iniPath);
        outIniPath[iniCap - 1u] = '\0';
    }

    static char s_in[16384];
    static char s_out[18432];
    if (!ReadTextFile(iniPath, s_in, sizeof(s_in))) return false;

    size_t pos = 0u;
    int removed = 0;
    bool inPlugins = (hackType == ANYLINK_HACK_PEERPRESSURE);
    const char* p = s_in;
    while (*p) {
        const char* nl = strchr(p, '\n');
        const size_t rawLen = nl ? static_cast<size_t>(nl - p) : strlen(p);
        size_t cleanLen = rawLen;
        if (cleanLen > 0u && p[cleanLen - 1u] == '\r') --cleanLen;
        char trimmed[256];
        LaunchIni_TrimCopy(p, cleanLen, trimmed, sizeof(trimmed));

        if (hackType == ANYLINK_HACK_PEERPRESSURE) {
            if (trimmed[0] != '\0' && LaunchIni_IsConflictingPlugin(trimmed)) {
                ++removed;
            } else {
                if (!LaunchIni_Append(s_out, sizeof(s_out), pos, p, cleanLen)) return false;
                if (!LaunchIni_AppendStr(s_out, sizeof(s_out), pos, "\r\n")) return false;
            }
        } else {
            if (trimmed[0] == '[' && strchr(trimmed, ']') != NULL) {
                const char* close = strchr(trimmed, ']');
                char secName[64];
                LaunchIni_TrimCopy(trimmed + 1, static_cast<size_t>(close - (trimmed + 1)),
                                   secName, sizeof(secName));
                inPlugins = LaunchIni_EqualsNoCase(secName, "Plugins");
                if (!LaunchIni_Append(s_out, sizeof(s_out), pos, p, cleanLen)) return false;
                if (!LaunchIni_AppendStr(s_out, sizeof(s_out), pos, "\r\n")) return false;
            } else if (inPlugins && trimmed[0] != '\0' && trimmed[0] != ';' && trimmed[0] != '#') {
                const char* eq = strchr(trimmed, '=');
                int slot = 0;
                char val[192];
                val[0] = '\0';
                if (eq) {
                    char key[64];
                    LaunchIni_TrimCopy(trimmed, static_cast<size_t>(eq - trimmed), key, sizeof(key));
                    slot = LaunchIni_ParsePluginSlotKey(key);
                    LaunchIni_TrimCopy(eq + 1, strlen(eq + 1), val, sizeof(val));
                }
                if (slot >= 1 && slot <= 5 && LaunchIni_IsConflictingPlugin(val)) {
                    char emptyLine[32];
                    _snprintf(emptyLine, sizeof(emptyLine) - 1u, "plugin%d = \r\n", slot);
                    emptyLine[sizeof(emptyLine) - 1u] = '\0';
                    if (!LaunchIni_AppendStr(s_out, sizeof(s_out), pos, emptyLine)) return false;
                    ++removed;
                } else {
                    if (!LaunchIni_Append(s_out, sizeof(s_out), pos, p, cleanLen)) return false;
                    if (!LaunchIni_AppendStr(s_out, sizeof(s_out), pos, "\r\n")) return false;
                }
            } else {
                if (!LaunchIni_Append(s_out, sizeof(s_out), pos, p, cleanLen)) return false;
                if (!LaunchIni_AppendStr(s_out, sizeof(s_out), pos, "\r\n")) return false;
            }
        }
        if (!nl) break;
        p = nl + 1;
    }

    if (outRemoved) *outRemoved = removed;
    if (removed == 0) return true;
    const bool ok = WriteTextFileSafe(iniPath, s_out);
    ManagerLog("[INSTALLER] CleanConflictsOnly %s: removed=%d ok=%d", iniPath, removed, ok ? 1 : 0);
    return ok;
}

bool AnyLinkInstaller_Start(const AnyLinkInstallerOptions& opts) {
    if (InterlockedCompareExchange(&g_busy, 1, 0) != 0) return false;
    g_opts = opts;
    EnsureLock();
    EnterCriticalSection(&g_lock);
    memset(&g_snap, 0, sizeof(g_snap));
    g_snap.state = ANYLINK_INSTALL_WORKING;
    g_snap.progress = 5u;
    _snprintf(g_snap.stepText, sizeof(g_snap.stepText) - 1u, "Starting...");
    _snprintf(g_snap.message, sizeof(g_snap.message) - 1u, "Preparing AnyLink 360 installation...");
    LeaveCriticalSection(&g_lock);

    DWORD tid = 0u;
    HANDLE h = CreateThread(NULL, 256u * 1024u, InstallerWorkerThread, NULL, 0u, &tid);
    if (!h) {
        InterlockedExchange(&g_busy, 0);
        SetSnap(ANYLINK_INSTALL_ERROR, 0u, "ERROR", "Failed to create installer thread.");
        return false;
    }
    CloseHandle(h);
    return true;
}

void AnyLinkInstaller_RebootConsole() {
    // 3 = HalRebootQuiesceRoutine (reinicio caliente seguro estandar en Xbox 360).
    HalReturnToFirmware(3u);
}
