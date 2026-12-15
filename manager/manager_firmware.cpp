#include "manager_firmware.h"
#include "manager_https.h"
#include "manager_update.h"

#include <xtl.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>

void ManagerLog(const char* fmt, ...);

namespace {

static const char kFirmwareManifestUrl[] =
    "https://github.com/Tupapa2712/AnyLink360/releases/latest/download/firmware.txt";
static const char kFirmwareReleaseBase[] =
    "https://github.com/Tupapa2712/AnyLink360/releases/latest/download/";

static const unsigned int kMaxManifestBytes = 4096u;
static const unsigned long long kMaxPackBytes = 8ull * 1024ull * 1024ull;
static const unsigned int kMaxPackFiles = 256u;
static const unsigned int kMaxFirmwareFileBytes = 4u * 1024u * 1024u;
static const unsigned int kMaxFirmwareNameBytes = 96u;

static volatile LONG g_progressValue = 0;
static volatile LONG g_busy = 0;
static volatile LONG g_lockState = 0;
static CRITICAL_SECTION g_lock;
static AnyLinkFirmwareSnapshot g_snapshot;
static char g_startPluginPath[260];

static void SetErr(char* err, size_t errCap, const char* fmt, ...) {
    if (!err || errCap == 0u) return;
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf(err, errCap - 1u, fmt, ap);
    va_end(ap);
    err[errCap - 1u] = '\0';
}

static void TrimInPlace(char* s) {
    if (!s) return;
    char* p = s;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
    if (p != s) memmove(s, p, strlen(p) + 1u);
    size_t n = strlen(s);
    while (n > 0u && (s[n - 1u] == ' ' || s[n - 1u] == '\t' ||
                      s[n - 1u] == '\r' || s[n - 1u] == '\n')) {
        s[--n] = '\0';
    }
}

static bool StartsWithNoCase(const char* s, const char* prefix) {
    if (!s || !prefix) return false;
    return _strnicmp(s, prefix, strlen(prefix)) == 0;
}

static bool ContainsNoCase(const char* haystack, const char* needle) {
    if (!haystack || !needle) return false;
    const size_t n = strlen(needle);
    if (n == 0u) return true;
    for (const char* p = haystack; *p; ++p) {
        if (_strnicmp(p, needle, n) == 0) return true;
    }
    return false;
}

static unsigned int ReadU32LE(const unsigned char* p) {
    return static_cast<unsigned int>(p[0]) |
           (static_cast<unsigned int>(p[1]) << 8) |
           (static_cast<unsigned int>(p[2]) << 16) |
           (static_cast<unsigned int>(p[3]) << 24);
}

static unsigned short ReadU16LE(const unsigned char* p) {
    return static_cast<unsigned short>(static_cast<unsigned int>(p[0]) |
                                       (static_cast<unsigned int>(p[1]) << 8));
}

static bool ParseU64(const char* s, unsigned long long& out) {
    out = 0ull;
    if (!s) return false;
    while (*s == ' ' || *s == '\t') ++s;
    if (!*s) return false;
    while (*s) {
        if (*s < '0' || *s > '9') return false;
        const unsigned long long d = static_cast<unsigned long long>(*s - '0');
        if (out > (0xFFFFFFFFFFFFFFFFull - d) / 10ull) return false;
        out = out * 10ull + d;
        ++s;
    }
    return true;
}

static bool ParseU32(const char* s, unsigned long& out) {
    unsigned long long v = 0ull;
    if (!ParseU64(s, v) || v > 0xFFFFFFFFull) return false;
    out = static_cast<unsigned long>(v);
    return true;
}

static bool IsHex64(const char* s) {
    if (!s || strlen(s) != 64u) return false;
    for (int i = 0; i < 64; ++i) {
        const char c = s[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
              (c >= 'A' && c <= 'F'))) return false;
    }
    return true;
}

static void LowerHex(char* s) {
    if (!s) return;
    for (char* p = s; *p; ++p) {
        if (*p >= 'A' && *p <= 'F') *p = static_cast<char>(*p - 'A' + 'a');
    }
}

static bool IsSafeAssetName(const char* s) {
    if (!s || !s[0] || strlen(s) >= 128u) return false;
    if (strstr(s, "..") != NULL) return false;
    for (const char* p = s; *p; ++p) {
        if (*p == '/' || *p == '\\' || *p == ':' || *p == '?' || *p == '*') return false;
    }
    return true;
}

static bool FileExists(const char* path) {
    if (!path || !path[0]) return false;
    const DWORD attrs = GetFileAttributesA(path);
    return attrs != 0xFFFFFFFFu && (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0u;
}

static void DeleteIfExists(const char* path) {
    if (path && path[0]) DeleteFileA(path);
}

static void DirName(const char* path, char* out, size_t outCap) {
    if (!out || outCap < 2u) return;
    out[0] = '\0';
    if (!path) return;
    char tmp[520];
    _snprintf(tmp, sizeof(tmp) - 1u, "%s", path);
    tmp[sizeof(tmp) - 1u] = '\0';
    char* last = NULL;
    for (char* p = tmp; *p; ++p) {
        if (*p == '\\' || *p == '/') last = p;
    }
    if (!last) return;
    size_t n = static_cast<size_t>(last - tmp);
    if (n == 2u && tmp[1] == ':') n = 3u;
    if (n >= outCap) n = outCap - 1u;
    memcpy(out, tmp, n);
    out[n] = '\0';
}

static bool JoinPath(const char* dir, const char* leaf, char* out, size_t outCap) {
    if (!out || outCap < 2u) return false;
    if (!dir || !dir[0]) {
        _snprintf(out, outCap - 1u, "%s", leaf ? leaf : "");
        out[outCap - 1u] = '\0';
        return true;
    }
    const size_t n = strlen(dir);
    const bool hasSep = (n > 0u && (dir[n - 1u] == '\\' || dir[n - 1u] == '/'));
    const int written = _snprintf(out, outCap - 1u, "%s%s%s",
                                  dir, hasSep ? "" : "\\", leaf ? leaf : "");
    out[outCap - 1u] = '\0';
    return written > 0 && static_cast<size_t>(written) < outCap;
}

static bool EnsureDir(const char* path) {
    if (!path || !path[0]) return false;
    if (CreateDirectoryA(path, NULL)) return true;
    return GetLastError() == ERROR_ALREADY_EXISTS;
}

static bool GetDriveRoot(const char* path, char* root, size_t rootCap) {
    if (!root || rootCap < 4u) return false;
    root[0] = '\0';
    if (!path || !path[0]) return false;
    char tmp[520];
    _snprintf(tmp, sizeof(tmp) - 1u, "%s", path);
    tmp[sizeof(tmp) - 1u] = '\0';
    TrimInPlace(tmp);
    for (char* p = tmp; *p; ++p) {
        if (*p == '/') *p = '\\';
    }
    const char* p = tmp;
    if (StartsWithNoCase(p, "\\??\\")) p += 4;

    const char* value = NULL;
    if (StartsWithNoCase(p, "\\Device\\Harddisk0\\Partition1")) value = "Hdd1:";
    else if (StartsWithNoCase(p, "\\Device\\Mass0")) value = "Usb0:";
    else if (StartsWithNoCase(p, "\\Device\\Mass1")) value = "Usb1:";
    else if (StartsWithNoCase(p, "\\Device\\Mass2")) value = "Usb2:";
    else if (StartsWithNoCase(p, "Hdd:\\")) value = "Hdd1:";
    else if (StartsWithNoCase(p, "Usb:\\")) value = "Usb0:";
    else {
        const char* colon = strchr(p, ':');
        if (colon && (colon - p) >= 1 && (colon - p) < 16) {
            const size_t n = static_cast<size_t>(colon - p) + 1u;
            if (n >= rootCap) return false;
            memcpy(root, p, n);
            root[n] = '\0';
            return true;
        }
        return false;
    }
    if (strlen(value) >= rootCap) return false;
    strcpy(root, value);
    return true;
}

static bool ResolveFirmwareDir(const char* pluginPath, char* out, size_t outCap) {
    char root[32];
    bool haveRoot = GetDriveRoot(pluginPath, root, sizeof(root));
    if (!haveRoot) {
        char managerPath[260];
        if (AnyLinkUpdate_GetManagerPath(managerPath, sizeof(managerPath))) {
            haveRoot = GetDriveRoot(managerPath, root, sizeof(root));
        }
    }
    if (!haveRoot) {
        strcpy(root, "Hdd1:");
    }

    char apps[260];
    char appDir[260];
    char fwDir[260];
    if (!JoinPath(root, "Apps", apps, sizeof(apps))) return false;
    if (!JoinPath(apps, "AnyLink 360", appDir, sizeof(appDir))) return false;
    if (!JoinPath(appDir, "firmware", fwDir, sizeof(fwDir))) return false;

    if (!EnsureDir(apps)) return false;
    if (!EnsureDir(appDir)) return false;
    if (!EnsureDir(fwDir)) return false;
    if (strlen(fwDir) >= outCap) return false;
    strcpy(out, fwDir);
    return true;
}

static void EnsureLock() {
    if (InterlockedCompareExchange(&g_lockState, 1, 0) == 0) {
        InitializeCriticalSection(&g_lock);
        InterlockedExchange(&g_lockState, 2);
        return;
    }
    while (InterlockedCompareExchange(&g_lockState, 0, 0) != 2) Sleep(1);
}

static void SetProgressValue(long value) {
    if (value < 0) value = 0;
    if (value > 100) value = 100;
    InterlockedExchange(&g_progressValue, value);
}

static void SetStateLocked(unsigned long state, const char* fmt, ...) {
    EnterCriticalSection(&g_lock);
    g_snapshot.state = state;
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf(g_snapshot.message, sizeof(g_snapshot.message) - 1u, fmt, ap);
    va_end(ap);
    g_snapshot.message[sizeof(g_snapshot.message) - 1u] = '\0';
    LeaveCriticalSection(&g_lock);
}

static void SetVersionLocked(const char* versionText, unsigned long fileCount) {
    EnterCriticalSection(&g_lock);
    if (versionText) {
        _snprintf(g_snapshot.versionText, sizeof(g_snapshot.versionText) - 1u, "%s", versionText);
        g_snapshot.versionText[sizeof(g_snapshot.versionText) - 1u] = '\0';
    }
    g_snapshot.fileCount = fileCount;
    LeaveCriticalSection(&g_lock);
}

struct FirmwareManifest {
    unsigned long manifest;
    char versionText[32];
    char packName[128];
    char shaPack[65];
    unsigned long long sizePack;
    unsigned long fileCount;
    bool hasSize;
    bool hasFileCount;
};

static bool ParseManifest(char* text, FirmwareManifest& m, char* err, size_t errCap) {
    memset(&m, 0, sizeof(m));
    if (!text) { SetErr(err, errCap, "firmware.txt vacio"); return false; }
    char* p = text;
    while (*p) {
        char* line = p;
        char* nl = strchr(p, '\n');
        if (nl) { *nl = '\0'; p = nl + 1; }
        else { p += strlen(p); }
        TrimInPlace(line);
        if (!line[0] || line[0] == '#' || line[0] == ';') continue;
        char* eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char* key = line;
        char* val = eq + 1;
        TrimInPlace(key);
        TrimInPlace(val);

        if (_stricmp(key, "manifest") == 0) {
            unsigned long v = 0ul;
            if (!ParseU32(val, v) || v != 1ul) {
                SetErr(err, errCap, "firmware.txt con manifest invalido");
                return false;
            }
            m.manifest = v;
        } else if (_stricmp(key, "version") == 0) {
            _snprintf(m.versionText, sizeof(m.versionText) - 1u, "%s", val);
            m.versionText[sizeof(m.versionText) - 1u] = '\0';
        } else if (_stricmp(key, "pack") == 0) {
            _snprintf(m.packName, sizeof(m.packName) - 1u, "%s", val);
            m.packName[sizeof(m.packName) - 1u] = '\0';
        } else if (_stricmp(key, "sha256_pack") == 0) {
            _snprintf(m.shaPack, sizeof(m.shaPack) - 1u, "%s", val);
            m.shaPack[sizeof(m.shaPack) - 1u] = '\0';
        } else if (_stricmp(key, "size_pack") == 0) {
            if (!ParseU64(val, m.sizePack)) {
                SetErr(err, errCap, "firmware.txt con size_pack invalido");
                return false;
            }
            m.hasSize = true;
        } else if (_stricmp(key, "files") == 0) {
            if (!ParseU32(val, m.fileCount)) {
                SetErr(err, errCap, "firmware.txt con files invalido");
                return false;
            }
            m.hasFileCount = true;
        }
    }

    if (m.manifest != 1ul) { SetErr(err, errCap, "firmware.txt sin manifest=1"); return false; }
    if (!m.versionText[0]) { SetErr(err, errCap, "firmware.txt sin version"); return false; }
    if (!IsSafeAssetName(m.packName)) {
        SetErr(err, errCap, "firmware.txt con nombre de pack invalido");
        return false;
    }
    if (!IsHex64(m.shaPack)) {
        SetErr(err, errCap, "firmware.txt con sha256_pack invalido");
        return false;
    }
    LowerHex(m.shaPack);
    if (!m.hasSize || m.sizePack == 0ull || m.sizePack > kMaxPackBytes) {
        SetErr(err, errCap, "firmware.txt con size_pack invalido");
        return false;
    }
    if (!m.hasFileCount || m.fileCount == 0ul || m.fileCount > kMaxPackFiles) {
        SetErr(err, errCap, "firmware.txt con files invalido");
        return false;
    }
    return true;
}

static bool FetchManifest(FirmwareManifest& m, char* err, size_t errCap) {
    char text[kMaxManifestBytes];
    memset(text, 0, sizeof(text));
    size_t len = 0u;
    char httpErr[256];
    httpErr[0] = '\0';
    if (!AnyLinkHttpsGet(kFirmwareManifestUrl, text, sizeof(text), &len,
                         NULL, kMaxManifestBytes, NULL, 0u,
                         NULL, NULL, httpErr, sizeof(httpErr))) {
        SetErr(err, errCap, "firmware.txt: %s", httpErr[0] ? httpErr : "error de red/TLS");
        return false;
    }
    if (len == 0u || len >= sizeof(text)) {
        SetErr(err, errCap, "firmware.txt vacio o demasiado grande");
        return false;
    }
    text[len] = '\0';
    return ParseManifest(text, m, err, errCap);
}

struct DownloadProgressCtx {
    LONG base;
    LONG span;
};

static void DownloadProgress(unsigned long long received,
                             unsigned long long total,
                             void* userData) {
    DownloadProgressCtx* p = static_cast<DownloadProgressCtx*>(userData);
    if (!p || total == 0ull) return;
    const unsigned long long pct =
        (received * static_cast<unsigned long long>(p->span)) / total;
    SetProgressValue(p->base + static_cast<long>(pct));
}

static bool IsAllowedFirmwareName(const unsigned char* name, unsigned short len) {
    if (!name || len < 1u || len > kMaxFirmwareNameBytes) return false;
    char tmp[128];
    for (unsigned short i = 0; i < len; ++i) {
        const unsigned char c = name[i];
        if (c < 0x20u || c > 0x7Eu) return false;
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' ||
            c == '"' || c == '<' || c == '>' || c == '|') return false;
        tmp[i] = static_cast<char>(c);
    }
    tmp[len] = '\0';
    if (strstr(tmp, "..") != NULL) return false;
    const size_t n = strlen(tmp);
    if (n < 5u) return false;
    const char* ext = tmp + n - 4u;
    if (_stricmp(ext, ".bin") != 0 && _stricmp(ext, ".hcd") != 0) return false;
    if (ContainsNoCase(tmp, "xone_dongle") || ContainsNoCase(tmp, "FW_ACC")) return false;
    return true;
}

struct PackEntry {
    const unsigned char* name;
    unsigned short nameLen;
    const unsigned char* data;
    unsigned int dataLen;
};

static bool ParsePack(unsigned char* pack, size_t packSize,
                      unsigned long expectedFiles,
                      PackEntry* entries, unsigned long& entryCount,
                      char* err, size_t errCap) {
    if (!pack || packSize < 16u) {
        SetErr(err, errCap, "Pack de firmware demasiado pequeno");
        return false;
    }
    if (memcmp(pack, "ALFWPACK", 8u) != 0) {
        SetErr(err, errCap, "Pack de firmware con magic invalido");
        return false;
    }
    const unsigned int version = ReadU32LE(pack + 8u);
    if (version != 1u) {
        SetErr(err, errCap, "Version de pack no soportada: %lu", version);
        return false;
    }
    const unsigned int count = ReadU32LE(pack + 12u);
    if (count == 0u || count > kMaxPackFiles) {
        SetErr(err, errCap, "Cantidad de archivos invalida");
        return false;
    }
    if (expectedFiles != 0ul && count != expectedFiles) {
        SetErr(err, errCap, "El pack tiene %lu archivos; firmware.txt esperaba %lu",
               count, expectedFiles);
        return false;
    }

    size_t off = 16u;
    for (unsigned int i = 0; i < count; ++i) {
        if (off + 2u > packSize) {
            SetErr(err, errCap, "Pack truncado (nombre)");
            return false;
        }
        const unsigned short nameLen = ReadU16LE(pack + off);
        off += 2u;
        if (off + nameLen > packSize) {
            SetErr(err, errCap, "Pack truncado (nombre)");
            return false;
        }
        const unsigned char* name = pack + off;
        off += nameLen;
        if (!IsAllowedFirmwareName(name, nameLen)) {
            SetErr(err, errCap, "Nombre de firmware no permitido en el pack");
            return false;
        }
        for (unsigned int j = 0; j < i; ++j) {
            if (entries[j].nameLen == nameLen &&
                _strnicmp(reinterpret_cast<const char*>(entries[j].name),
                          reinterpret_cast<const char*>(name), nameLen) == 0) {
                SetErr(err, errCap, "Firmware duplicado en el pack");
                return false;
            }
        }
        if (off + 4u > packSize) {
            SetErr(err, errCap, "Pack truncado (longitud)");
            return false;
        }
        const unsigned int dataLen = ReadU32LE(pack + off);
        off += 4u;
        if (dataLen == 0u || dataLen > kMaxFirmwareFileBytes ||
            off + dataLen > packSize) {
            SetErr(err, errCap, "Pack truncado o archivo demasiado grande");
            return false;
        }
        entries[i].name = name;
        entries[i].nameLen = nameLen;
        entries[i].data = pack + off;
        entries[i].dataLen = dataLen;
        off += dataLen;
    }
    if (off != packSize) {
        SetErr(err, errCap, "Pack con datos extra al final");
        return false;
    }
    entryCount = count;
    return true;
}

static bool InstallPack(const char* firmwareDir,
                        const unsigned char* pack, size_t packSize,
                        unsigned long expectedFiles,
                        char* err, size_t errCap) {
    PackEntry entries[kMaxPackFiles];
    unsigned long count = 0ul;
    if (!ParsePack(const_cast<unsigned char*>(pack), packSize, expectedFiles,
                   entries, count, err, errCap)) {
        return false;
    }

    for (unsigned long i = 0; i < count; ++i) {
        char leaf[128];
        memcpy(leaf, entries[i].name, entries[i].nameLen);
        leaf[entries[i].nameLen] = '\0';
        char path[520];
        if (!JoinPath(firmwareDir, leaf, path, sizeof(path))) {
            SetErr(err, errCap, "Ruta de firmware demasiado larga");
            return false;
        }
        SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
        FILE* out = fopen(path, "wb");
        if (!out) {
            SetErr(err, errCap, "No se pudo escribir %s", leaf);
            return false;
        }
        const bool wrote = fwrite(entries[i].data, 1u, entries[i].dataLen, out) == entries[i].dataLen;
        if (fclose(out) != 0) {
            SetErr(err, errCap, "No se pudo cerrar %s", leaf);
            return false;
        }
        if (!wrote) {
            SetErr(err, errCap, "No se pudo escribir %s", leaf);
            return false;
        }
        SetProgressValue(82l + static_cast<long>((i + 1ul) * 16ul / count));
    }
    return true;
}

static bool DownloadPack(const char* firmwareDir, const FirmwareManifest& m,
                         char* tempPath, size_t tempPathCap,
                         char* err, size_t errCap) {
    if (!JoinPath(firmwareDir, "firmware.pack.tmp", tempPath, tempPathCap)) {
        SetErr(err, errCap, "Ruta temporal demasiado larga");
        return false;
    }
    DeleteIfExists(tempPath);
    FILE* f = fopen(tempPath, "wb");
    if (!f) {
        SetErr(err, errCap, "No se pudo crear archivo temporal");
        return false;
    }
    char url[512];
    _snprintf(url, sizeof(url) - 1u, "%s%s", kFirmwareReleaseBase, m.packName);
    url[sizeof(url) - 1u] = '\0';
    char sha[65];
    char httpErr[256];
    httpErr[0] = '\0';
    DownloadProgressCtx pctx;
    pctx.base = 5l;
    pctx.span = 70l;
    const bool ok = AnyLinkHttpsGet(url, NULL, 0u, NULL, f, kMaxPackBytes,
                                    sha, sizeof(sha),
                                    DownloadProgress, &pctx,
                                    httpErr, sizeof(httpErr));
    if (fclose(f) != 0) {
        DeleteIfExists(tempPath);
        SetErr(err, errCap, "No se pudo cerrar el pack descargado");
        return false;
    }
    if (!ok) {
        DeleteIfExists(tempPath);
        SetErr(err, errCap, "Descarga de %s: %s", m.packName,
               httpErr[0] ? httpErr : "error de red/TLS");
        return false;
    }
    if (_stricmp(sha, m.shaPack) != 0) {
        DeleteIfExists(tempPath);
        SetErr(err, errCap, "SHA256 del pack incorrecto");
        return false;
    }
    return true;
}

static bool FirmwareWorker(char* err, size_t errCap) {
    char firmwareDir[260];
    if (!ResolveFirmwareDir(g_startPluginPath, firmwareDir, sizeof(firmwareDir))) {
        SetErr(err, errCap, "No se pudo preparar Apps\\\\AnyLink 360\\\\firmware");
        return false;
    }
    EnterCriticalSection(&g_lock);
    _snprintf(g_snapshot.firmwareDir, sizeof(g_snapshot.firmwareDir) - 1u, "%s", firmwareDir);
    g_snapshot.firmwareDir[sizeof(g_snapshot.firmwareDir) - 1u] = '\0';
    LeaveCriticalSection(&g_lock);

    SetProgressValue(1l);
    SetStateLocked(ANYLINK_FIRMWARE_CHECKING, "Consultando firmware.txt en GitHub Releases...");
    FirmwareManifest manifest;
    if (!FetchManifest(manifest, err, errCap)) return false;
    SetVersionLocked(manifest.versionText, manifest.fileCount);
    SetProgressValue(3l);

    SetStateLocked(ANYLINK_FIRMWARE_DOWNLOADING, "Descargando %s...", manifest.packName);
    char tempPath[260];
    if (!DownloadPack(firmwareDir, manifest, tempPath, sizeof(tempPath), err, errCap))
        return false;

    SetStateLocked(ANYLINK_FIRMWARE_VERIFYING, "Verificando SHA256 y estructura del pack...");
    SetProgressValue(78l);

    FILE* f = fopen(tempPath, "rb");
    if (!f) {
        SetErr(err, errCap, "No se pudo abrir el pack descargado");
        DeleteIfExists(tempPath);
        return false;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        DeleteIfExists(tempPath);
        SetErr(err, errCap, "No se pudo leer el tamano del pack");
        return false;
    }
    const long sizeLong = ftell(f);
    if (sizeLong <= 0 || static_cast<unsigned long long>(sizeLong) > kMaxPackBytes) {
        fclose(f);
        DeleteIfExists(tempPath);
        SetErr(err, errCap, "Tamano de pack invalido");
        return false;
    }
    const size_t packSize = static_cast<size_t>(sizeLong);
    if (manifest.hasSize && static_cast<unsigned long long>(packSize) != manifest.sizePack) {
        fclose(f);
        DeleteIfExists(tempPath);
        SetErr(err, errCap, "El tamano del pack no coincide con firmware.txt");
        return false;
    }
    rewind(f);
    unsigned char* pack = static_cast<unsigned char*>(malloc(packSize));
    if (!pack) {
        fclose(f);
        DeleteIfExists(tempPath);
        SetErr(err, errCap, "Sin memoria para el pack de firmware");
        return false;
    }
    const size_t got = fread(pack, 1u, packSize, f);
    fclose(f);
    if (got != packSize) {
        free(pack);
        DeleteIfExists(tempPath);
        SetErr(err, errCap, "No se pudo leer completo el pack");
        return false;
    }

    SetStateLocked(ANYLINK_FIRMWARE_INSTALLING, "Instalando %lu archivos de firmware...",
                   manifest.fileCount);
    const bool installed = InstallPack(firmwareDir, pack, packSize,
                                       manifest.fileCount, err, errCap);
    free(pack);
    DeleteIfExists(tempPath);
    if (!installed) return false;

    SetProgressValue(100l);
    SetStateLocked(ANYLINK_FIRMWARE_DONE_REBOOT,
                   "Firmware actualizado (%lu archivos). Reinicia la consola para cargarlo.",
                   manifest.fileCount);
    ManagerLog("[FIRMWARE] Paquete v%s instalado en %s (%lu archivos).",
               manifest.versionText, firmwareDir, manifest.fileCount);
    return true;
}

static DWORD WINAPI FirmwareThreadProc(LPVOID) {
    char err[320];
    err[0] = '\0';
    ManagerLog("[FIRMWARE] Iniciando descarga de firmware desde GitHub Releases.");
    if (!FirmwareWorker(err, sizeof(err))) {
        SetStateLocked(ANYLINK_FIRMWARE_ERROR, "%s", err[0] ? err : "Error desconocido");
        ManagerLog("[FIRMWARE] ERROR: %s", err[0] ? err : "desconocido");
    }
    InterlockedExchange(&g_busy, 0);
    return 0;
}

} // namespace

void AnyLinkFirmware_Init() {
    EnsureLock();
    EnterCriticalSection(&g_lock);
    memset(&g_snapshot, 0, sizeof(g_snapshot));
    _snprintf(g_snapshot.message, sizeof(g_snapshot.message) - 1u,
              "Listo para descargar el paquete de firmware desde GitHub Releases.");
    g_snapshot.message[sizeof(g_snapshot.message) - 1u] = '\0';
    LeaveCriticalSection(&g_lock);
    SetProgressValue(0);
}

void AnyLinkFirmware_GetSnapshot(AnyLinkFirmwareSnapshot& out) {
    EnsureLock();
    EnterCriticalSection(&g_lock);
    out = g_snapshot;
    LeaveCriticalSection(&g_lock);
    out.progress = static_cast<unsigned long>(InterlockedCompareExchange(&g_progressValue, 0, 0));
}

bool AnyLinkFirmware_IsBusy() {
    return InterlockedCompareExchange(&g_busy, 0, 0) != 0;
}

bool AnyLinkFirmware_Start(const char* pluginPath) {
    EnsureLock();
    if (AnyLinkUpdate_IsBusy() || InterlockedCompareExchange(&g_busy, 0, 0) != 0)
        return false;

    EnterCriticalSection(&g_lock);
    _snprintf(g_startPluginPath, sizeof(g_startPluginPath) - 1u, "%s", pluginPath ? pluginPath : "");
    g_startPluginPath[sizeof(g_startPluginPath) - 1u] = '\0';
    memset(&g_snapshot, 0, sizeof(g_snapshot));
    _snprintf(g_snapshot.message, sizeof(g_snapshot.message) - 1u,
              "Iniciando descarga del paquete de firmware...");
    g_snapshot.message[sizeof(g_snapshot.message) - 1u] = '\0';
    g_snapshot.state = ANYLINK_FIRMWARE_CHECKING;
    LeaveCriticalSection(&g_lock);
    SetProgressValue(0);
    InterlockedExchange(&g_busy, 1);

    DWORD tid = 0u;
    HANDLE th = CreateThread(NULL, 256u * 1024u, FirmwareThreadProc, NULL, 0u, &tid);
    if (!th) {
        SetStateLocked(ANYLINK_FIRMWARE_ERROR, "No se pudo iniciar el hilo de firmware");
        InterlockedExchange(&g_busy, 0);
        return false;
    }
    CloseHandle(th);
    return true;
}
