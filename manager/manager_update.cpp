#include "manager_update.h"
#include "manager_https.h"
#include "../src/anylink_ipc.h"
#include "../src/build_id.h"
#include "../src/launch_ini_editor.h"
#include "inc/bearssl_hash.h"

#include <xtl.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>

void ManagerLog(const char* fmt, ...);

#define ANYLINK_RELEASE_BASE "https://github.com/Tupapa2712/AnyLink360/releases/latest/download/"

typedef struct _ANSI_STRING_XE {
    USHORT Length;
    USHORT MaximumLength;
    PCHAR  Buffer;
} ANSI_STRING_XE;

typedef struct _UNICODE_STRING_XE {
    USHORT Length;
    USHORT MaximumLength;
    PWSTR  Buffer;
} UNICODE_STRING_XE;

typedef struct _LDR_ENTRY_XE {
    LIST_ENTRY InLoadOrderLinks;
    LIST_ENTRY InClosureOrderLinks;
    LIST_ENTRY InInitializationOrderLinks;
    PVOID NtHeadersBase;
    PVOID ImageBase;
    DWORD SizeOfNtImage;
    UNICODE_STRING_XE FullDllName;
} LDR_ENTRY_XE, *PLDR_ENTRY_XE;

extern "C" {
    LONG __stdcall XexGetModuleHandle(LPCSTR moduleName, PHANDLE hand);
    LONG __stdcall XexGetProcedureAddress(HANDLE hand, DWORD dwOrdinal, PVOID* address);
}

namespace {

static const char kManifestUrl[] = ANYLINK_RELEASE_BASE "update.txt";
static const unsigned int kMaxManifestBytes = 4096u;
static const unsigned long long kMaxXexBytes = 32ull * 1024ull * 1024ull;

static volatile LONG g_progressValue = 0;
static volatile LONG g_busy = 0;
static volatile LONG g_lockState = 0;
static CRITICAL_SECTION g_lock;
static AnyLinkUpdateSnapshot g_snapshot;
static AnyLinkUpdatePluginInfo g_pluginInfo;
static char g_pendingLaunchPath[260];
static volatile LONG g_pendingLaunch = 0;
static volatile LONG g_manualVariant = 0;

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
    const size_t n = strlen(prefix);
    return _strnicmp(s, prefix, n) == 0;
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

static bool FileExists(const char* path) {
    if (!path || !path[0]) return false;
    const DWORD attrs = GetFileAttributesA(path);
    return attrs != 0xFFFFFFFFu && (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0u;
}

static void NormalizePath(const char* in, char* out, size_t outCap) {
    if (!out || outCap < 2u) return;
    out[0] = '\0';
    if (!in) return;
    char tmp[520];
    _snprintf(tmp, sizeof(tmp) - 1u, "%s", in);
    tmp[sizeof(tmp) - 1u] = '\0';
    TrimInPlace(tmp);
    size_t n = strlen(tmp);
    if (n >= 2u && tmp[0] == '"' && tmp[n - 1u] == '"') {
        memmove(tmp, tmp + 1u, n - 2u);
        tmp[n - 2u] = '\0';
        n -= 2u;
    }
    for (size_t i = 0; i < n; ++i) {
        if (tmp[i] == '/') tmp[i] = '\\';
    }
    const char* p = tmp;
    if (StartsWithNoCase(p, "\\??\\")) p += 4;
    char mapped[520];
    if (StartsWithNoCase(p, "\\Device\\Harddisk0\\Partition1")) {
        _snprintf(mapped, sizeof(mapped) - 1u, "Hdd1:%s", p + 28);
        mapped[sizeof(mapped) - 1u] = '\0';
        p = mapped;
    } else if (StartsWithNoCase(p, "\\Device\\Mass0")) {
        _snprintf(mapped, sizeof(mapped) - 1u, "Usb0:%s", p + 13);
        mapped[sizeof(mapped) - 1u] = '\0';
        p = mapped;
    } else if (StartsWithNoCase(p, "\\Device\\Mass1")) {
        _snprintf(mapped, sizeof(mapped) - 1u, "Usb1:%s", p + 13);
        mapped[sizeof(mapped) - 1u] = '\0';
        p = mapped;
    } else if (StartsWithNoCase(p, "\\Device\\Mass2")) {
        _snprintf(mapped, sizeof(mapped) - 1u, "Usb2:%s", p + 13);
        mapped[sizeof(mapped) - 1u] = '\0';
        p = mapped;
    } else if (StartsWithNoCase(p, "\\Device\\Mass3")) {
        _snprintf(mapped, sizeof(mapped) - 1u, "Usb3:%s", p + 13);
        mapped[sizeof(mapped) - 1u] = '\0';
        p = mapped;
    } else if (StartsWithNoCase(p, "\\Device\\BuiltInMuSfc")) {
        _snprintf(mapped, sizeof(mapped) - 1u, "IntMu:%s", p + 20);
        mapped[sizeof(mapped) - 1u] = '\0';
        p = mapped;
    } else if (StartsWithNoCase(p, "\\Device\\BuiltInMuMmcStorage")) {
        _snprintf(mapped, sizeof(mapped) - 1u, "IntMu:%s", p + 27);
        mapped[sizeof(mapped) - 1u] = '\0';
        p = mapped;
    } else if (StartsWithNoCase(p, "Hdd:\\")) {
        _snprintf(mapped, sizeof(mapped) - 1u, "Hdd1:%s", p + 4);
        mapped[sizeof(mapped) - 1u] = '\0';
        p = mapped;
    } else if (StartsWithNoCase(p, "Usb:\\")) {
        _snprintf(mapped, sizeof(mapped) - 1u, "Usb0:%s", p + 4);
        mapped[sizeof(mapped) - 1u] = '\0';
        p = mapped;
    }
    _snprintf(out, outCap - 1u, "%s", p);
    out[outCap - 1u] = '\0';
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

static void JoinPath(const char* dir, const char* leaf, char* out, size_t outCap) {
    if (!out || outCap < 2u) return;
    if (!dir || !dir[0]) {
        _snprintf(out, outCap - 1u, "%s", leaf ? leaf : "");
        out[outCap - 1u] = '\0';
        return;
    }
    const size_t n = strlen(dir);
    const bool hasSep = (n > 0u && (dir[n - 1u] == '\\' || dir[n - 1u] == '/'));
    _snprintf(out, outCap - 1u, "%s%s%s", dir, hasSep ? "" : "\\", leaf ? leaf : "");
    out[outCap - 1u] = '\0';
}

static bool SamePath(const char* a, const char* b) {
    if (!a || !b) return false;
    return _stricmp(a, b) == 0;
}

static bool CopyFileContents(const char* src, const char* dst) {
    if (!src || !dst || SamePath(src, dst)) return false;
    FILE* in = fopen(src, "rb");
    if (!in) return false;
    FILE* out = fopen(dst, "wb");
    if (!out) { fclose(in); return false; }
    unsigned char buf[16384];
    bool ok = true;
    for (;;) {
        const size_t n = fread(buf, 1u, sizeof(buf), in);
        if (n == 0u) {
            if (ferror(in)) ok = false;
            break;
        }
        if (fwrite(buf, 1u, n, out) != n || ferror(out)) { ok = false; break; }
    }
    if (fclose(out) != 0) ok = false;
    fclose(in);
    return ok;
}

static void DeleteIfExists(const char* path) {
    if (path && path[0]) DeleteFileA(path);
}

static bool Sha256File(const char* path, char outHex[65]) {
    if (!outHex) return false;
    outHex[0] = '\0';
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    br_sha256_context ctx;
    br_sha256_init(&ctx);
    unsigned char buf[16384];
    for (;;) {
        const size_t n = fread(buf, 1u, sizeof(buf), f);
        if (n == 0u) break;
        br_sha256_update(&ctx, buf, n);
    }
    const bool readOk = !ferror(f);
    fclose(f);
    if (!readOk) return false;
    unsigned char digest[32];
    br_sha256_out(&ctx, digest);
    static const char kHex[] = "0123456789abcdef";
    for (int i = 0; i < 32; ++i) {
        outHex[i * 2] = kHex[digest[i] >> 4];
        outHex[i * 2 + 1] = kHex[digest[i] & 15];
    }
    outHex[64] = '\0';
    return true;
}

static bool IsHex64(const char* s) {
    if (!s || strlen(s) != 64u) return false;
    for (int i = 0; i < 64; ++i) {
        const char c = s[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return false;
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
    if (!s || !s[0]) return false;
    if (strlen(s) >= 128u) return false;
    if (strstr(s, "..") != NULL) return false;
    for (const char* p = s; *p; ++p) {
        if (*p == '/' || *p == '\\' || *p == ':' || *p == '?' || *p == '*') return false;
    }
    return true;
}

static bool ParseVersion(const char* s, unsigned long& out) {
    out = 0u;
    if (!s) return false;
    while (*s == ' ' || *s == '\t') ++s;
    if (*s == 'v' || *s == 'V') ++s;
    unsigned long parts[3] = { 0u, 0u, 0u };
    int count = 0;
    while (count < 3) {
        if (*s < '0' || *s > '9') return false;
        unsigned long v = 0u;
        while (*s >= '0' && *s <= '9') {
            v = v * 10u + static_cast<unsigned long>(*s - '0');
            if (v > 255u) return false;
            ++s;
        }
        parts[count++] = v;
        if (*s == '.') {
            ++s;
            if (count >= 3) return false;
            continue;
        }
        break;
    }
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') ++s;
    if (*s != '\0') return false;
    out = (parts[0] << 16) | (parts[1] << 8) | parts[2];
    return true;
}

static void FormatVersion(unsigned long v, char* out, size_t outCap) {
    if (!out || outCap == 0u) return;
    _snprintf(out, outCap - 1u, "%lu.%lu.%lu",
              (v >> 16) & 0xFFu, (v >> 8) & 0xFFu, v & 0xFFu);
    out[outCap - 1u] = '\0';
}

static bool FindBytes(const unsigned char* data, size_t size, const char* needle, size_t& offset) {
    if (!data || !needle) return false;
    const size_t n = strlen(needle);
    if (n == 0u || size < n) return false;
    for (size_t i = 0; i + n <= size; ++i) {
        if (memcmp(data + i, needle, n) == 0) {
            offset = i;
            return true;
        }
    }
    return false;
}

static bool ReadPluginMarkers(const char* path, unsigned long& variant,
                              unsigned long& version, bool& hasVersion,
                              char* buildOut, size_t buildCap) {
    variant = 0u;
    version = 0u;
    hasVersion = false;
    if (buildOut && buildCap) buildOut[0] = '\0';
    if (!path || !path[0]) return false;
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    const long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 8 * 1024 * 1024) { fclose(f); return false; }
    unsigned char* data = reinterpret_cast<unsigned char*>(malloc(static_cast<size_t>(sz)));
    if (!data) { fclose(f); return false; }
    const size_t got = fread(data, 1u, static_cast<size_t>(sz), f);
    fclose(f);
    if (got != static_cast<size_t>(sz)) { free(data); return false; }

    size_t off = 0u;
    if (FindBytes(data, got, "ANYLINK_BUILD_VARIANT=PEERPRESSURE", off)) variant = ANYLINK_BUILD_VARIANT_PEERPRESSURE;
    else if (FindBytes(data, got, "ANYLINK_BUILD_VARIANT=RGH", off)) variant = ANYLINK_BUILD_VARIANT_RGH;
    else if (FindBytes(data, got, "ANYLINK_BUILD_VARIANT=XEUNSHACKLE", off)) variant = ANYLINK_BUILD_VARIANT_XE;
    else if (FindBytes(data, got, "ANYLINK_BUILD_VARIANT=XE", off)) variant = ANYLINK_BUILD_VARIANT_XE;

    if (FindBytes(data, got, "ANYLINK_RELEASE_VERSION=", off)) {
        char vtxt[32];
        size_t j = 0u;
        for (; j < sizeof(vtxt) - 1u && off + 24u + j < got; ++j) {
            const unsigned char c = data[off + 24u + j];
            if (c == '\0' || c == '\r' || c == '\n' || c == ' ' || c == ',' || c == ']') break;
            vtxt[j] = static_cast<char>(c);
        }
        vtxt[j] = '\0';
        unsigned long parsed = 0u;
        if (ParseVersion(vtxt, parsed)) {
            version = parsed;
            hasVersion = true;
        }
    }
    if (buildOut && buildCap && FindBytes(data, got, "ANYLINK_BUILD_ID=", off)) {
        size_t j = 0u;
        for (; j < buildCap - 1u && off + 18u + j < got; ++j) {
            const unsigned char c = data[off + 18u + j];
            if (c == '\0' || c == '\r' || c == '\n' || c == ' ' || c == ',' || c == ']') break;
            buildOut[j] = static_cast<char>(c);
        }
        buildOut[j] = '\0';
    }
    free(data);
    return variant != 0u || hasVersion;
}

static void InferVariantFromName(const char* path, unsigned long& variant) {
    if (variant != 0u || !path) return;
    if (ContainsNoCase(path, "xeunshackle") || ContainsNoCase(path, "_xe")) variant = ANYLINK_BUILD_VARIANT_XE;
    else if (ContainsNoCase(path, "peerpressure") || ContainsNoCase(path, "_pp")) variant = ANYLINK_BUILD_VARIANT_PEERPRESSURE;
    else if (ContainsNoCase(path, "rgh")) variant = ANYLINK_BUILD_VARIANT_RGH;
}

struct Manifest {
    unsigned long version;
    char versionText[32];
    char buildText[40];
    char rghAsset[128];
    char xeAsset[128];
    char ppAsset[128];
    char managerAsset[128];
    char shaRgh[65];
    char shaXe[65];
    char shaPp[65];
    char shaManager[65];
};

static bool ParseManifest(char* text, Manifest& m, char* err, size_t errCap) {
    memset(&m, 0, sizeof(m));
    if (!text) { SetErr(err, errCap, "Manifiesto vacio"); return false; }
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
        if (_stricmp(key, "version") == 0) {
            _snprintf(m.versionText, sizeof(m.versionText) - 1u, "%s", val);
            m.versionText[sizeof(m.versionText) - 1u] = '\0';
            if (!ParseVersion(val, m.version)) {
                SetErr(err, errCap, "Version invalida en update.txt");
                return false;
            }
        } else if (_stricmp(key, "build") == 0) {
            _snprintf(m.buildText, sizeof(m.buildText) - 1u, "%s", val);
            m.buildText[sizeof(m.buildText) - 1u] = '\0';
        } else if (_stricmp(key, "rgh") == 0) {
            _snprintf(m.rghAsset, sizeof(m.rghAsset) - 1u, "%s", val);
            m.rghAsset[sizeof(m.rghAsset) - 1u] = '\0';
        } else if (_stricmp(key, "xe") == 0) {
            _snprintf(m.xeAsset, sizeof(m.xeAsset) - 1u, "%s", val);
            m.xeAsset[sizeof(m.xeAsset) - 1u] = '\0';
        } else if (_stricmp(key, "pp") == 0) {
            _snprintf(m.ppAsset, sizeof(m.ppAsset) - 1u, "%s", val);
            m.ppAsset[sizeof(m.ppAsset) - 1u] = '\0';
        } else if (_stricmp(key, "manager") == 0) {
            _snprintf(m.managerAsset, sizeof(m.managerAsset) - 1u, "%s", val);
            m.managerAsset[sizeof(m.managerAsset) - 1u] = '\0';
        } else if (_stricmp(key, "sha256_rgh") == 0) {
            _snprintf(m.shaRgh, sizeof(m.shaRgh) - 1u, "%s", val);
            m.shaRgh[sizeof(m.shaRgh) - 1u] = '\0';
        } else if (_stricmp(key, "sha256_xe") == 0) {
            _snprintf(m.shaXe, sizeof(m.shaXe) - 1u, "%s", val);
            m.shaXe[sizeof(m.shaXe) - 1u] = '\0';
        } else if (_stricmp(key, "sha256_pp") == 0) {
            _snprintf(m.shaPp, sizeof(m.shaPp) - 1u, "%s", val);
            m.shaPp[sizeof(m.shaPp) - 1u] = '\0';
        } else if (_stricmp(key, "sha256_manager") == 0) {
            _snprintf(m.shaManager, sizeof(m.shaManager) - 1u, "%s", val);
            m.shaManager[sizeof(m.shaManager) - 1u] = '\0';
        }
    }
    if (!m.versionText[0] || !m.version) { SetErr(err, errCap, "update.txt sin version"); return false; }
    if (!IsSafeAssetName(m.rghAsset) || !IsSafeAssetName(m.xeAsset) ||
        !IsSafeAssetName(m.ppAsset) ||
        !IsSafeAssetName(m.managerAsset)) {
        SetErr(err, errCap, "update.txt con nombre de asset invalido");
        return false;
    }
    if (!IsHex64(m.shaRgh) || !IsHex64(m.shaXe) ||
        !IsHex64(m.shaPp) || !IsHex64(m.shaManager)) {
        SetErr(err, errCap, "update.txt con SHA256 invalido");
        return false;
    }
    LowerHex(m.shaRgh);
    LowerHex(m.shaXe);
    LowerHex(m.shaPp);
    LowerHex(m.shaManager);
    return true;
}

static const char* const kManagerCandidates[] = {
    "Hdd1:\\Apps\\AnyLink 360 Manager\\default.xex",
    "Usb0:\\Apps\\AnyLink 360 Manager\\default.xex",
    "Usb1:\\Apps\\AnyLink 360 Manager\\default.xex",
    "Usb2:\\Apps\\AnyLink 360 Manager\\default.xex",
    "Usb3:\\Apps\\AnyLink 360 Manager\\default.xex",
    "Hdd1:\\Apps\\AnyLink 360 Manager\\AnyLink360_Manager.xex",
    "Usb0:\\Apps\\AnyLink 360 Manager\\AnyLink360_Manager.xex",
    "Usb1:\\Apps\\AnyLink 360 Manager\\AnyLink360_Manager.xex",
    "Usb2:\\Apps\\AnyLink 360 Manager\\AnyLink360_Manager.xex",
    "Usb3:\\Apps\\AnyLink 360 Manager\\AnyLink360_Manager.xex",
    "Hdd1:\\Apps\\AnyLink 360\\default.xex",
    "Usb0:\\Apps\\AnyLink 360\\default.xex",
    "Usb1:\\Apps\\AnyLink 360\\default.xex",
    "Usb2:\\Apps\\AnyLink 360\\default.xex",
    "Usb3:\\Apps\\AnyLink 360\\default.xex",
    "Hdd1:\\Apps\\AnyLink 360\\AnyLink360_Manager.xex",
    "Usb0:\\Apps\\AnyLink 360\\AnyLink360_Manager.xex",
    "Usb1:\\Apps\\AnyLink 360\\AnyLink360_Manager.xex",
    "Usb2:\\Apps\\AnyLink 360\\AnyLink360_Manager.xex",
    "Usb3:\\Apps\\AnyLink 360\\AnyLink360_Manager.xex",
    "Hdd1:\\AnyLink360_Manager.xex",
    "Usb0:\\AnyLink360_Manager.xex",
    "Usb1:\\AnyLink360_Manager.xex",
    "Usb2:\\AnyLink360_Manager.xex",
    "Usb3:\\AnyLink360_Manager.xex",
    "IntMu:\\Apps\\AnyLink 360 Manager\\default.xex",
    "IntMu:\\Apps\\AnyLink 360\\default.xex",
    "IntMu:\\Apps\\AnyLink 360\\AnyLink360_Manager.xex",
    "IntMu:\\AnyLink360_Manager.xex"
};

static bool AnsiImageToPath(ANSI_STRING_XE* s, char* out, size_t outCap) {
    if (!s || !out || outCap < 2u) return false;
    if (!s->Buffer) return false;
    const unsigned int len = s->Length;
    if (len == 0u || len > s->MaximumLength || len >= 520u) return false;
    char tmp[520];
    memcpy(tmp, s->Buffer, len);
    tmp[len] = '\0';
    NormalizePath(tmp, out, outCap);
    return FileExists(out);
}

static bool GetSelfPathFromXeImage(char* out, size_t outCap) {
    HANDLE hKernel = NULL;
    static const char* kKernelNames[] = { "xboxkrnl.exe", "xboxkrnl", "XboxKrnl.exe" };
    for (size_t i = 0; i < sizeof(kKernelNames) / sizeof(kKernelNames[0]); ++i) {
        hKernel = NULL;
        if (XexGetModuleHandle(kKernelNames[i], &hKernel) == 0 && hKernel) break;
    }
    if (!hKernel) return false;
    void* data = NULL;
    if (XexGetProcedureAddress(hKernel, 326u, &data) != 0 || !data) return false;
    __try {
        // La exportacion 326 es un ANSI_STRING. Algunas builds antiguas la
        // exponen como puntero al ANSI_STRING; se prueban ambas formas.
        ANSI_STRING_XE* s = reinterpret_cast<ANSI_STRING_XE*>(data);
        if (AnsiImageToPath(s, out, outCap)) {
            ManagerLog("[UPDATE] Ruta del Manager (XeImageFileName): %s", out);
            return true;
        }
        ANSI_STRING_XE** pp = reinterpret_cast<ANSI_STRING_XE**>(data);
        if (pp && *pp && AnsiImageToPath(*pp, out, outCap)) {
            ManagerLog("[UPDATE] Ruta del Manager (XeImageFileName*): %s", out);
            return true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return false;
}

static bool GetSelfPathFromLdr(char* out, size_t outCap) {
    static const char* kNames[] = {
        "default.xex",
        "AnyLink360Manager.xex",
        "AnyLink360_Manager.xex",
        "AnyLink360_Manager_update.xex"
    };
    HANDLE handles[4] = { NULL, NULL, NULL, NULL };
    for (int i = 0; i < 4; ++i) {
        XexGetModuleHandle(kNames[i], &handles[i]);
    }
    for (int i = 0; i < 4; ++i) {
        if (!handles[i]) continue;
        __try {
            PLDR_ENTRY_XE ldr = reinterpret_cast<PLDR_ENTRY_XE>(handles[i]);
            if (!ldr->FullDllName.Buffer) continue;
            const unsigned int chars = ldr->FullDllName.Length / sizeof(wchar_t);
            if (chars == 0u || chars >= 520u) continue;
            char tmp[520];
            unsigned int j = 0u;
            for (; j < chars; ++j) {
                const wchar_t c = ldr->FullDllName.Buffer[j];
                if (!c) break;
                tmp[j] = (c < 0x80) ? static_cast<char>(c) : '?';
            }
            tmp[j] = '\0';
            NormalizePath(tmp, out, outCap);
            if (FileExists(out)) {
                ManagerLog("[UPDATE] Ruta del Manager (LDR): %s", out);
                return true;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    return false;
}

static bool GetSelfPath(char* out, size_t outCap) {
    if (!out || outCap < 2u) return false;
    out[0] = '\0';
    if (GetSelfPathFromXeImage(out, outCap)) return true;
    if (GetSelfPathFromLdr(out, outCap)) return true;
    for (size_t i = 0; i < sizeof(kManagerCandidates) / sizeof(kManagerCandidates[0]); ++i) {
        char p[260];
        NormalizePath(kManagerCandidates[i], p, sizeof(p));
        if (FileExists(p)) {
            _snprintf(out, outCap - 1u, "%s", p);
            out[outCap - 1u] = '\0';
            return true;
        }
    }
    return false;
}

static bool FindPluginPathInLaunchIni(char* out, size_t outCap) {
    static const char* kLaunchIniPaths[] = {
        "Hdd1:\\launch.ini",
        "Hdd:\\launch.ini",
        "Usb0:\\launch.ini",
        "Usb1:\\launch.ini",
        "Usb2:\\launch.ini",
        "Usb3:\\launch.ini",
        "Usb:\\launch.ini",
        "IntMu:\\launch.ini"
    };
    for (size_t i = 0; i < sizeof(kLaunchIniPaths) / sizeof(kLaunchIniPaths[0]); ++i) {
        char iniPath[260];
        NormalizePath(kLaunchIniPaths[i], iniPath, sizeof(iniPath));
        FILE* f = fopen(iniPath, "rb");
        if (!f) continue;
        char line[512];
        while (fgets(line, sizeof(line), f)) {
            TrimInPlace(line);
            if (!line[0] || line[0] == ';' || line[0] == '#') continue;
            if (!ContainsNoCase(line, "anylink")) continue;
            char* eq = strchr(line, '=');
            if (!eq) continue;
            char* val = eq + 1;
            TrimInPlace(val);
            if (ContainsNoCase(val, "manager")) continue;
            if (!ContainsNoCase(val, ".xex")) continue;
            char candidate[520];
            NormalizePath(val, candidate, sizeof(candidate));
            if (FileExists(candidate)) {
                _snprintf(out, outCap - 1u, "%s", candidate);
                out[outCap - 1u] = '\0';
                fclose(f);
                return true;
            }
        }
        fclose(f);
    }
    return false;
}

static bool FindPluginPathInPploaderIni(char* out, size_t outCap) {
    // pploader carga este archivo desde la raiz de USB (prioridad) o HDD.
    static const char* kIniPaths[] = {
        "Usb0:\\pploader.ini",
        "Usb:\\pploader.ini",
        "Usb1:\\pploader.ini",
        "Usb2:\\pploader.ini",
        "Usb3:\\pploader.ini",
        "Hdd1:\\pploader.ini",
        "Hdd:\\pploader.ini",
        "IntMu:\\pploader.ini"
    };
    for (size_t i = 0; i < sizeof(kIniPaths) / sizeof(kIniPaths[0]); ++i) {
        char iniPath[260];
        NormalizePath(kIniPaths[i], iniPath, sizeof(iniPath));
        FILE* f = fopen(iniPath, "rb");
        if (!f) continue;
        char line[512];
        bool inPlugins = false;
        while (fgets(line, sizeof(line), f)) {
            TrimInPlace(line);
            if (!line[0] || line[0] == ';' || line[0] == '#') continue;
            if (line[0] == '[') {
                char* close = strchr(line + 1, ']');
                if (!close) { inPlugins = false; continue; }
                *close = '\0';
                char* section = line + 1;
                TrimInPlace(section);
                inPlugins = _stricmp(section, "Plugins") == 0;
                continue;
            }
            if (!inPlugins) continue;
            if (_strnicmp(line, "Plugin", 6) != 0) continue;
            if (!ContainsNoCase(line, "anylink")) continue;
            if (!ContainsNoCase(line, ".xex")) continue;
            char* eq = strchr(line, '=');
            if (!eq) continue;
            char* val = eq + 1;
            TrimInPlace(val);
            char* comment = strpbrk(val, ";#");
            if (comment) *comment = '\0';
            TrimInPlace(val);
            if (ContainsNoCase(val, "manager")) continue;
            char candidate[520];
            NormalizePath(val, candidate, sizeof(candidate));
            if (FileExists(candidate)) {
                _snprintf(out, outCap - 1u, "%s", candidate);
                out[outCap - 1u] = '\0';
                fclose(f);
                return true;
            }
        }
        fclose(f);
    }
    return false;
}

static bool GetDrivePrefix(const char* path, char* out, size_t outCap) {
    if (!path || !out || outCap < 4u) return false;
    out[0] = '\0';
    const char* colon = strchr(path, ':');
    if (!colon) return false;
    const size_t n = static_cast<size_t>(colon - path) + 1u;
    if (n < 2u || n >= outCap) return false;
    for (size_t i = 0; i < n - 1u; ++i) {
        const char c = path[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9'))) return false;
    }
    memcpy(out, path, n);
    out[n] = '\0';
    return true;
}

static bool FindPluginPathOnDrive(const char* drive, char* out, size_t outCap) {
    if (!drive || !drive[0]) return false;
    static const char* const kRels[] = {
        "AnyLink360.xex",
        "Plugins\\AnyLink360.xex",
        "Apps\\AnyLink 360\\AnyLink360.xex",
        "DashLaunch\\Plugins\\AnyLink360.xex",
        "PeerPressure\\AnyLink360.xex",
        "PeerPressure\\AnyLink360_PeerPressure.xex",
        "AnyLink360_RGH.xex",
        "AnyLink360_XeUnshackle.xex"
    };
    for (size_t i = 0; i < sizeof(kRels) / sizeof(kRels[0]); ++i) {
        char p[260];
        _snprintf(p, sizeof(p) - 1u, "%s\\%s", drive, kRels[i]);
        p[sizeof(p) - 1u] = '\0';
        if (FileExists(p)) {
            _snprintf(out, outCap - 1u, "%s", p);
            out[outCap - 1u] = '\0';
            return true;
        }
    }
    return false;
}

static bool FindPluginPath(char* out, size_t outCap, bool preferPploader) {
    // Prioridad: la unidad real donde esta corriendo el Manager (auto-deteccion).
    char selfPath[260];
    if (GetSelfPath(selfPath, sizeof(selfPath))) {
        char drive[16];
        if (GetDrivePrefix(selfPath, drive, sizeof(drive))) {
            if (FindPluginPathOnDrive(drive, out, outCap)) return true;
        }
    }
    if (preferPploader) {
        if (FindPluginPathInPploaderIni(out, outCap)) return true;
        if (FindPluginPathInLaunchIni(out, outCap)) return true;
    } else {
        if (FindPluginPathInLaunchIni(out, outCap)) return true;
        if (FindPluginPathInPploaderIni(out, outCap)) return true;
    }
    static const char* kCandidates[] = {
        "Hdd1:\\AnyLink360.xex",
        "Hdd:\\AnyLink360.xex",
        "Usb0:\\AnyLink360.xex",
        "Usb1:\\AnyLink360.xex",
        "Usb2:\\AnyLink360.xex",
        "Usb3:\\AnyLink360.xex",
        "Hdd1:\\AnyLink360_RGH.xex",
        "Hdd1:\\AnyLink360_RGH_JTAG.xex",
        "Hdd1:\\AnyLink360_XeUnshackle.xex",
        "Usb0:\\AnyLink360_RGH.xex",
        "Usb0:\\AnyLink360_RGH_JTAG.xex",
        "Usb0:\\AnyLink360_XeUnshackle.xex",
        "Hdd1:\\Plugins\\AnyLink360.xex",
        "Usb0:\\Plugins\\AnyLink360.xex",
        "Hdd1:\\DashLaunch\\Plugins\\AnyLink360.xex",
        "Usb0:\\DashLaunch\\Plugins\\AnyLink360.xex",
        "Hdd1:\\Apps\\AnyLink 360\\AnyLink360.xex",
        "Usb0:\\Apps\\AnyLink 360\\AnyLink360.xex",
        "Hdd1:\\PeerPressure\\AnyLink360.xex",
        "Usb0:\\PeerPressure\\AnyLink360.xex",
        "Hdd1:\\PeerPressure\\AnyLink360_PeerPressure.xex",
        "Usb0:\\PeerPressure\\AnyLink360_PeerPressure.xex",
        "Usb1:\\AnyLink360.xex",
        "Usb1:\\Plugins\\AnyLink360.xex",
        "Usb2:\\AnyLink360.xex",
        "Usb2:\\Plugins\\AnyLink360.xex",
        "Usb3:\\AnyLink360.xex",
        "Usb3:\\Plugins\\AnyLink360.xex",
        "Usb1:\\AnyLink360_RGH.xex",
        "Usb1:\\AnyLink360_XeUnshackle.xex",
        "IntMu:\\AnyLink360.xex",
        "IntMu:\\Plugins\\AnyLink360.xex"
    };
    for (size_t i = 0; i < sizeof(kCandidates) / sizeof(kCandidates[0]); ++i) {
        char p[260];
        NormalizePath(kCandidates[i], p, sizeof(p));
        if (FileExists(p)) {
            _snprintf(out, outCap - 1u, "%s", p);
            out[outCap - 1u] = '\0';
            return true;
        }
    }
    return false;
}

static void ResolvePluginInfo(AnyLinkUpdatePluginInfo& info) {
    char normalized[260];
    NormalizePath(info.path, normalized, sizeof(normalized));
    _snprintf(info.path, sizeof(info.path) - 1u, "%s", normalized);
    info.path[sizeof(info.path) - 1u] = '\0';
    if (!info.path[0] || !FileExists(info.path)) {
        info.path[0] = '\0';
        const unsigned long manual =
            static_cast<unsigned long>(InterlockedCompareExchange(&g_manualVariant, 0, 0));
        const bool preferPploader = (manual == ANYLINK_BUILD_VARIANT_PEERPRESSURE);
        if (!FindPluginPath(info.path, sizeof(info.path), preferPploader)) {
            info.path[0] = '\0';
        }
    }
    if (info.path[0]) {
        unsigned long mv = 0u;
        unsigned long mr = 0u;
        bool hasVer = false;
        ReadPluginMarkers(info.path, mv, mr, hasVer, info.buildId, sizeof(info.buildId));
        if (mv != 0u && info.variant == 0u) info.variant = mv;
        if (info.version == 0u && hasVer) info.version = mr;
        InferVariantFromName(info.path, info.variant);
    }
}

static bool ReadIniValue(const char* file, const char* key, char* out, size_t outCap) {
    if (!file || !key || !out || outCap < 2u) return false;
    out[0] = '\0';
    FILE* f = fopen(file, "rb");
    if (!f) return false;
    char line[512];
    while (fgets(line, sizeof(line), f)) {
        TrimInPlace(line);
        if (!line[0] || line[0] == '#' || line[0] == ';') continue;
        char* eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char* k = line;
        char* v = eq + 1;
        TrimInPlace(k);
        TrimInPlace(v);
        if (_stricmp(k, key) == 0) {
            _snprintf(out, outCap - 1u, "%s", v);
            out[outCap - 1u] = '\0';
            fclose(f);
            return true;
        }
    }
    fclose(f);
    return false;
}

static void SetProgressValue(long value) {
    if (value < 0) value = 0;
    if (value > 100) value = 100;
    InterlockedExchange(&g_progressValue, value);
}

static void EnsureUpdateLock() {
    if (InterlockedCompareExchange(&g_lockState, 1, 0) == 0) {
        InitializeCriticalSection(&g_lock);
        memset(&g_snapshot, 0, sizeof(g_snapshot));
        g_snapshot.currentManagerVersion = ANYLINK_RELEASE_VERSION;
        _snprintf(g_snapshot.currentManagerVersionText,
                  sizeof(g_snapshot.currentManagerVersionText) - 1u,
                  "%s", ANYLINK_RELEASE_VERSION_STR);
        g_snapshot.currentManagerVersionText[sizeof(g_snapshot.currentManagerVersionText) - 1u] = '\0';
        InterlockedExchange(&g_lockState, 2);
    } else {
        while (InterlockedCompareExchange(&g_lockState, 0, 0) != 2) Sleep(1);
    }
}

static void SetSnapshotState(unsigned long state, const char* message) {
    EnsureUpdateLock();
    EnterCriticalSection(&g_lock);
    g_snapshot.state = state;
    if (message) {
        _snprintf(g_snapshot.message, sizeof(g_snapshot.message) - 1u, "%s", message);
        g_snapshot.message[sizeof(g_snapshot.message) - 1u] = '\0';
    } else {
        g_snapshot.message[0] = '\0';
    }
    LeaveCriticalSection(&g_lock);
}

static void SetSnapshotPlugin(const AnyLinkUpdatePluginInfo& info) {
    EnsureUpdateLock();
    EnterCriticalSection(&g_lock);
    g_snapshot.pluginActive = info.active;
    g_snapshot.currentPluginVersion = info.version;
    g_snapshot.variant = info.variant;
    _snprintf(g_snapshot.pluginPath, sizeof(g_snapshot.pluginPath) - 1u, "%s", info.path);
    g_snapshot.pluginPath[sizeof(g_snapshot.pluginPath) - 1u] = '\0';
    if (info.version) FormatVersion(info.version, g_snapshot.currentPluginVersionText,
                                    sizeof(g_snapshot.currentPluginVersionText));
    else g_snapshot.currentPluginVersionText[0] = '\0';
    LeaveCriticalSection(&g_lock);
}

static void SetSnapshotManifest(const Manifest& m) {
    EnsureUpdateLock();
    EnterCriticalSection(&g_lock);
    g_snapshot.manifestVersion = m.version;
    _snprintf(g_snapshot.latestVersionText, sizeof(g_snapshot.latestVersionText) - 1u, "%s", m.versionText);
    g_snapshot.latestVersionText[sizeof(g_snapshot.latestVersionText) - 1u] = '\0';
    LeaveCriticalSection(&g_lock);
}

static void SetSnapshotManagerPath(const char* path) {
    EnsureUpdateLock();
    EnterCriticalSection(&g_lock);
    _snprintf(g_snapshot.managerPath, sizeof(g_snapshot.managerPath) - 1u, "%s", path ? path : "");
    g_snapshot.managerPath[sizeof(g_snapshot.managerPath) - 1u] = '\0';
    LeaveCriticalSection(&g_lock);
}

struct DownloadProgressCtx {
    LONG base;
    LONG span;
};

static void DownloadProgressCallback(unsigned long long received,
                                     unsigned long long total,
                                     void* userData) {
    DownloadProgressCtx* p = static_cast<DownloadProgressCtx*>(userData);
    if (!p || total == 0ull) return;
    unsigned long long pct = (received * static_cast<unsigned long long>(p->span)) / total;
    SetProgressValue(p->base + static_cast<long>(pct));
}

static bool DownloadAsset(const char* assetName, const char* destPath, const char* expectedSha,
                          long progressBase, long progressSpan, char* err, size_t errCap) {
    if (!IsSafeAssetName(assetName)) {
        SetErr(err, errCap, "Nombre de asset invalido");
        return false;
    }
    if (!destPath || !destPath[0]) {
        SetErr(err, errCap, "Destino de descarga vacio");
        return false;
    }
    char url[512];
    _snprintf(url, sizeof(url) - 1u, "%s%s", ANYLINK_RELEASE_BASE, assetName);
    url[sizeof(url) - 1u] = '\0';
    DeleteIfExists(destPath);
    FILE* f = fopen(destPath, "wb");
    if (!f) {
        SetErr(err, errCap, "No se pudo crear archivo temporal");
        return false;
    }
    char sha[65];
    char httpErr[256];
    httpErr[0] = '\0';
    DownloadProgressCtx pctx;
    pctx.base = progressBase;
    pctx.span = progressSpan;
    const bool ok = AnyLinkHttpsGet(url, NULL, 0u, NULL, f, kMaxXexBytes,
                                    sha, sizeof(sha),
                                    DownloadProgressCallback, &pctx,
                                    httpErr, sizeof(httpErr));
    if (fclose(f) != 0) {
        DeleteIfExists(destPath);
        SetErr(err, errCap, "No se pudo cerrar archivo temporal");
        return false;
    }
    if (!ok) {
        DeleteIfExists(destPath);
        SetErr(err, errCap, "Descarga de %s: %s", assetName,
               httpErr[0] ? httpErr : "error de red/TLS");
        return false;
    }
    if (_stricmp(sha, expectedSha) != 0) {
        DeleteIfExists(destPath);
        SetErr(err, errCap, "SHA256 incorrecto para %s", assetName);
        return false;
    }
    return true;
}

static bool FetchManifest(Manifest& m, char* err, size_t errCap) {
    char text[kMaxManifestBytes];
    memset(text, 0, sizeof(text));
    size_t len = 0u;
    char httpErr[256];
    httpErr[0] = '\0';
    if (!AnyLinkHttpsGet(kManifestUrl, text, sizeof(text), &len,
                         NULL, kMaxManifestBytes, NULL, 0u,
                         NULL, NULL, httpErr, sizeof(httpErr))) {
        SetErr(err, errCap, "update.txt: %s", httpErr[0] ? httpErr : "error de red/TLS");
        return false;
    }
    if (len == 0u) {
        SetErr(err, errCap, "update.txt vacio");
        return false;
    }
    return ParseManifest(text, m, err, errCap);
}

static bool BackupFile(const char* target, const char* backup, char* err, size_t errCap) {
    if (!FileExists(target)) return true;
    if (!backup || !backup[0]) {
        SetErr(err, errCap, "Ruta de backup invalida");
        return false;
    }
    if (!CopyFileContents(target, backup)) {
        SetErr(err, errCap, "No se pudo crear copia de seguridad");
        return false;
    }
    return true;
}

static bool ReplaceFileSafely(const char* stage, const char* target, const char* backup,
                              const char* expectedSha, char* err, size_t errCap) {
    if (!FileExists(stage)) {
        SetErr(err, errCap, "Archivo temporal inexistente");
        return false;
    }
    if (!BackupFile(target, backup, err, errCap)) return false;
    if (!CopyFileContents(stage, target)) {
        if (FileExists(backup)) CopyFileContents(backup, target);
        SetErr(err, errCap, "No se pudo reemplazar el archivo (puede estar en uso)");
        return false;
    }
    char sha[65];
    if (!Sha256File(target, sha) || _stricmp(sha, expectedSha) != 0) {
        if (FileExists(backup)) CopyFileContents(backup, target);
        SetErr(err, errCap, "SHA256 incorrecto tras reemplazo; backup restaurado");
        return false;
    }
    return true;
}

static bool WriteSelfUpdateState(const char* statePath, const char* versionText,
                                 const char* target, const char* source,
                                 const char* sha256, const char* backup,
                                 char* err, size_t errCap) {
    FILE* f = fopen(statePath, "wb");
    if (!f) {
        SetErr(err, errCap, "No se pudo crear estado de actualizacion");
        return false;
    }
    fprintf(f, "version=%s\r\n", versionText ? versionText : "");
    fprintf(f, "manager_target=%s\r\n", target ? target : "");
    fprintf(f, "manager_source=%s\r\n", source ? source : "");
    fprintf(f, "manager_sha256=%s\r\n", sha256 ? sha256 : "");
    fprintf(f, "manager_backup=%s\r\n", backup ? backup : "");
    const bool ok = (ferror(f) == 0);
    if (fclose(f) != 0 || !ok) {
        SetErr(err, errCap, "No se pudo escribir estado de actualizacion");
        DeleteIfExists(statePath);
        return false;
    }
    return true;
}

static bool ApplySelfUpdateFailure(const char* message, char* outMessage, size_t outCap) {
    EnsureUpdateLock();
    EnterCriticalSection(&g_lock);
    _snprintf(g_snapshot.message, sizeof(g_snapshot.message) - 1u, "%s", message);
    g_snapshot.message[sizeof(g_snapshot.message) - 1u] = '\0';
    g_snapshot.state = ANYLINK_UPDATE_ERROR;
    LeaveCriticalSection(&g_lock);
    if (outMessage && outCap > 0u) {
        _snprintf(outMessage, outCap - 1u, "%s", message);
        outMessage[outCap - 1u] = '\0';
    }
    return false;
}

enum UpdateWorkerResult {
    UPDATE_WORKER_ERROR = 0,
    UPDATE_WORKER_UP_TO_DATE = 1,
    UPDATE_WORKER_REBOOT = 2,
    UPDATE_WORKER_RELAUNCH = 3
};

static int DoUpdate(char* err, size_t errCap, char* launchPath, size_t launchCap) {
    AnyLinkUpdatePluginInfo info;
    {
        EnsureUpdateLock();
        EnterCriticalSection(&g_lock);
        info = g_pluginInfo;
        LeaveCriticalSection(&g_lock);
    }

    char selfPath[260];
    if (!GetSelfPath(selfPath, sizeof(selfPath))) {
        SetErr(err, errCap, "No se pudo localizar el Manager instalado");
        return UPDATE_WORKER_ERROR;
    }
    SetSnapshotManagerPath(selfPath);

    ResolvePluginInfo(info);
    if (info.variant == 0u) {
        const unsigned long mv = static_cast<unsigned long>(InterlockedCompareExchange(&g_manualVariant, 0, 0));
        if (mv == ANYLINK_BUILD_VARIANT_RGH || mv == ANYLINK_BUILD_VARIANT_XE ||
            mv == ANYLINK_BUILD_VARIANT_PEERPRESSURE) info.variant = mv;
    }
    SetSnapshotPlugin(info);

    SetProgressValue(2);
    SetSnapshotState(ANYLINK_UPDATE_CHECKING, "Consultando GitHub Releases...");

    Manifest man;
    if (!FetchManifest(man, err, errCap)) return UPDATE_WORKER_ERROR;
    SetSnapshotManifest(man);
    ManagerLog("[UPDATE] manifest v%s | plugin v%lu variante=%lu ruta=%s | manager=%s",
               man.versionText, info.version, info.variant,
               info.path[0] ? info.path : "(no)", selfPath);
    SetProgressValue(8);

    const unsigned long currentManager = ANYLINK_RELEASE_VERSION;
    const bool managerSameVersionNewRevision = LaunchIni_IsSameVersionNewRevision(
        man.version, currentManager, man.buildText, ANYLINK_BUILD_ID);
    bool needManager = (man.version > currentManager) || managerSameVersionNewRevision;
    bool needPlugin;
    if (info.version == 0u) {
        needPlugin = true;
    } else {
        const bool pluginSameVersionNewRevision = LaunchIni_IsSameVersionNewRevision(
            man.version, info.version, man.buildText, info.buildId);
        needPlugin = (man.version > info.version) || pluginSameVersionNewRevision;
    }
    ManagerLog("[UPDATE] needManager=%d needPlugin=%d | localMgr=%s remoteBuild=%s mgrBuild=%s pluginVer=%lu pluginBuild=%s",
               needManager ? 1 : 0, needPlugin ? 1 : 0,
               ANYLINK_RELEASE_VERSION_STR, man.buildText[0] ? man.buildText : "?",
               ANYLINK_BUILD_ID, info.version, info.buildId[0] ? info.buildId : "?");

    if (!needManager && !needPlugin) {
        return UPDATE_WORKER_UP_TO_DATE;
    }

    const char* pluginAsset = NULL;
    const char* pluginSha = NULL;
    if (needPlugin) {
        if (!info.path[0]) {
            SetErr(err, errCap, "Plugin no localizado. Activa AnyLink o revisa launch.ini.");
            return UPDATE_WORKER_ERROR;
        }
        if (info.variant == ANYLINK_BUILD_VARIANT_RGH) {
            pluginAsset = man.rghAsset;
            pluginSha = man.shaRgh;
        } else if (info.variant == ANYLINK_BUILD_VARIANT_XE) {
            pluginAsset = man.xeAsset;
            pluginSha = man.shaXe;
        } else if (info.variant == ANYLINK_BUILD_VARIANT_PEERPRESSURE) {
            pluginAsset = man.ppAsset;
            pluginSha = man.shaPp;
        } else {
            SetErr(err, errCap, "No se pudo determinar la variante. Activa AnyLink o pulsa X y elige RGH/XE/PP.");
            return UPDATE_WORKER_ERROR;
        }
    }

    char managerDir[260];
    DirName(selfPath, managerDir, sizeof(managerDir));
    char managerStage[260];
    char managerState[260];
    char managerBackup[300];
    JoinPath(managerDir, "AnyLink360_Manager_update.xex", managerStage, sizeof(managerStage));
    JoinPath(managerDir, "AnyLink360_update.ini", managerState, sizeof(managerState));
    _snprintf(managerBackup, sizeof(managerBackup) - 1u, "%s.bak", selfPath);
    managerBackup[sizeof(managerBackup) - 1u] = '\0';

    char pluginDir[260];
    char pluginStage[260];
    char pluginBackup[300];
    pluginDir[0] = pluginStage[0] = pluginBackup[0] = '\0';
    if (needPlugin) {
        DirName(info.path, pluginDir, sizeof(pluginDir));
        JoinPath(pluginDir, "AnyLink360_update.xex", pluginStage, sizeof(pluginStage));
        _snprintf(pluginBackup, sizeof(pluginBackup) - 1u, "%s.bak", info.path);
        pluginBackup[sizeof(pluginBackup) - 1u] = '\0';
    }

    if (needPlugin) {
        SetSnapshotState(ANYLINK_UPDATE_DOWNLOADING, "Descargando plugin...");
        if (!DownloadAsset(pluginAsset, pluginStage, pluginSha, 12, 30, err, errCap)) {
            return UPDATE_WORKER_ERROR;
        }
        SetSnapshotState(ANYLINK_UPDATE_VERIFYING, "Verificando SHA256 del plugin...");
        SetProgressValue(45);
    }
    if (needManager) {
        SetSnapshotState(ANYLINK_UPDATE_DOWNLOADING, "Descargando Manager...");
        if (!DownloadAsset(man.managerAsset, managerStage, man.shaManager, 45, 35, err, errCap)) {
            return UPDATE_WORKER_ERROR;
        }
        SetSnapshotState(ANYLINK_UPDATE_VERIFYING, "Verificando SHA256 del Manager...");
        SetProgressValue(82);
    }

    if (needPlugin) {
        SetSnapshotState(ANYLINK_UPDATE_INSTALLING, "Instalando plugin y creando backup...");
        SetProgressValue(88);
        if (!ReplaceFileSafely(pluginStage, info.path, pluginBackup, pluginSha, err, errCap)) {
            DeleteIfExists(pluginStage);
            return UPDATE_WORKER_ERROR;
        }
        DeleteIfExists(pluginStage);
    }

    if (needManager) {
        SetSnapshotState(ANYLINK_UPDATE_INSTALLING, "Preparando reinicio del Manager...");
        SetProgressValue(94);
        if (!WriteSelfUpdateState(managerState, man.versionText, selfPath,
                                  managerStage, man.shaManager, managerBackup,
                                  err, errCap)) {
            DeleteIfExists(managerStage);
            return UPDATE_WORKER_ERROR;
        }
        if (!launchPath || launchCap == 0u || strlen(managerStage) >= launchCap) {
            DeleteIfExists(managerState);
            DeleteIfExists(managerStage);
            SetErr(err, errCap, "Ruta del Manager actualizado invalida");
            return UPDATE_WORKER_ERROR;
        }
        strcpy(launchPath, managerStage);
        return UPDATE_WORKER_RELAUNCH;
    }

    if (needPlugin) return UPDATE_WORKER_REBOOT;
    return UPDATE_WORKER_UP_TO_DATE;
}

static DWORD WINAPI UpdateThreadProc(LPVOID /*param*/) {
    char err[256];
    err[0] = '\0';
    char launch[260];
    launch[0] = '\0';
    const int result = DoUpdate(err, sizeof(err), launch, sizeof(launch));

    if (result == UPDATE_WORKER_ERROR) {
        ManagerLog("[UPDATE] ERROR: %s", err[0] ? err : "desconocido");
        SetSnapshotState(ANYLINK_UPDATE_ERROR, err[0] ? err : "Error desconocido");
        InterlockedExchange(&g_busy, 0);
        return 0;
    }
    if (result == UPDATE_WORKER_UP_TO_DATE) {
        ManagerLog("[UPDATE] Ya actualizado (v%s)", g_snapshot.latestVersionText);
        char msg[160];
        AnyLinkUpdateSnapshot snap;
        AnyLinkUpdate_GetSnapshot(snap);
        _snprintf(msg, sizeof(msg) - 1u, "Ya tienes la ultima version (v%s).",
                  snap.latestVersionText[0] ? snap.latestVersionText : "?");
        msg[sizeof(msg) - 1u] = '\0';
        SetProgressValue(100);
        SetSnapshotState(ANYLINK_UPDATE_UP_TO_DATE, msg);
        InterlockedExchange(&g_busy, 0);
        return 0;
    }
    if (result == UPDATE_WORKER_REBOOT) {
        ManagerLog("[UPDATE] Plugin actualizado; se requiere reinicio");
        char msg[200];
        AnyLinkUpdateSnapshot snap;
        AnyLinkUpdate_GetSnapshot(snap);
        _snprintf(msg, sizeof(msg) - 1u,
                  "Plugin actualizado a v%s. Reinicia la consola para usarlo.",
                  snap.latestVersionText[0] ? snap.latestVersionText : "?");
        msg[sizeof(msg) - 1u] = '\0';
        SetProgressValue(100);
        SetSnapshotState(ANYLINK_UPDATE_DONE_REBOOT, msg);
        InterlockedExchange(&g_busy, 0);
        return 0;
    }
    if (result == UPDATE_WORKER_RELAUNCH) {
        ManagerLog("[UPDATE] Manager preparado para relanzar: %s", launch);
        if (!launch[0]) {
            SetSnapshotState(ANYLINK_UPDATE_ERROR, "No se pudo preparar el relanzamiento");
            InterlockedExchange(&g_busy, 0);
            return 0;
        }
        EnsureUpdateLock();
        EnterCriticalSection(&g_lock);
        _snprintf(g_pendingLaunchPath, sizeof(g_pendingLaunchPath) - 1u, "%s", launch);
        g_pendingLaunchPath[sizeof(g_pendingLaunchPath) - 1u] = '\0';
        _snprintf(g_snapshot.message, sizeof(g_snapshot.message) - 1u,
                  "Manager actualizado. Iniciando nueva version...");
        g_snapshot.message[sizeof(g_snapshot.message) - 1u] = '\0';
        g_snapshot.state = ANYLINK_UPDATE_READY;
        LeaveCriticalSection(&g_lock);
        InterlockedExchange(&g_pendingLaunch, 1);
        return 0;
    }
    SetSnapshotState(ANYLINK_UPDATE_ERROR, "Error interno del actualizador");
    InterlockedExchange(&g_busy, 0);
    return 0;
}

} // namespace

void AnyLinkUpdate_Init() {
    EnsureUpdateLock();
}

void AnyLinkUpdate_GetSnapshot(AnyLinkUpdateSnapshot& out) {
    EnsureUpdateLock();
    EnterCriticalSection(&g_lock);
    out = g_snapshot;
    LeaveCriticalSection(&g_lock);
    out.progress = static_cast<unsigned long>(InterlockedCompareExchange(&g_progressValue, 0, 0));
}

bool AnyLinkUpdate_IsBusy() {
    return InterlockedCompareExchange(&g_busy, 0, 0) != 0 ||
           InterlockedCompareExchange(&g_pendingLaunch, 0, 0) != 0;
}

bool AnyLinkUpdate_HasPendingLaunch() {
    return InterlockedCompareExchange(&g_pendingLaunch, 0, 0) != 0;
}

void AnyLinkUpdate_SetManualVariant(unsigned long variant) {
    if (variant != ANYLINK_BUILD_VARIANT_RGH && variant != ANYLINK_BUILD_VARIANT_XE &&
        variant != ANYLINK_BUILD_VARIANT_PEERPRESSURE) variant = 0u;
    InterlockedExchange(&g_manualVariant, static_cast<LONG>(variant));
}

unsigned long AnyLinkUpdate_GetManualVariant() {
    return static_cast<unsigned long>(InterlockedCompareExchange(&g_manualVariant, 0, 0));
}

bool AnyLinkUpdate_GetManagerPath(char* out, size_t outCap) {
    if (!out || outCap < 2u) return false;
    out[0] = '\0';
    return GetSelfPath(out, outCap);
}

bool AnyLinkUpdate_Start(const AnyLinkUpdatePluginInfo& info) {
    EnsureUpdateLock();
    if (InterlockedCompareExchange(&g_busy, 0, 0) != 0 ||
        InterlockedCompareExchange(&g_pendingLaunch, 0, 0) != 0) {
        return false;
    }
    EnterCriticalSection(&g_lock);
    g_pluginInfo = info;
    memset(&g_snapshot, 0, sizeof(g_snapshot));
    g_snapshot.currentManagerVersion = ANYLINK_RELEASE_VERSION;
    _snprintf(g_snapshot.currentManagerVersionText,
              sizeof(g_snapshot.currentManagerVersionText) - 1u,
              "%s", ANYLINK_RELEASE_VERSION_STR);
    g_snapshot.currentManagerVersionText[sizeof(g_snapshot.currentManagerVersionText) - 1u] = '\0';
    g_snapshot.pluginActive = info.active;
    g_snapshot.currentPluginVersion = info.version;
    g_snapshot.variant = info.variant;
    _snprintf(g_snapshot.pluginPath, sizeof(g_snapshot.pluginPath) - 1u, "%s", info.path);
    g_snapshot.pluginPath[sizeof(g_snapshot.pluginPath) - 1u] = '\0';
    if (info.version) FormatVersion(info.version, g_snapshot.currentPluginVersionText,
                                    sizeof(g_snapshot.currentPluginVersionText));
    g_snapshot.state = ANYLINK_UPDATE_CHECKING;
    _snprintf(g_snapshot.message, sizeof(g_snapshot.message) - 1u, "Iniciando actualizacion...");
    LeaveCriticalSection(&g_lock);
    g_pendingLaunchPath[0] = '\0';
    InterlockedExchange(&g_pendingLaunch, 0);
    SetProgressValue(0);
    InterlockedExchange(&g_busy, 1);

    DWORD tid = 0u;
    HANDLE th = CreateThread(NULL, 256u * 1024u, UpdateThreadProc, NULL, 0u, &tid);
    if (!th) {
        SetSnapshotState(ANYLINK_UPDATE_ERROR, "No se pudo iniciar el hilo de actualizacion");
        InterlockedExchange(&g_busy, 0);
        return false;
    }
    CloseHandle(th);
    return true;
}

bool AnyLinkUpdate_LaunchPending() {
    if (InterlockedCompareExchange(&g_pendingLaunch, 0, 0) == 0) return false;
    char path[260];
    _snprintf(path, sizeof(path) - 1u, "%s", g_pendingLaunchPath);
    path[sizeof(path) - 1u] = '\0';
    if (!path[0]) {
        SetSnapshotState(ANYLINK_UPDATE_ERROR, "Ruta de relanzamiento vacia");
        InterlockedExchange(&g_pendingLaunch, 0);
        InterlockedExchange(&g_busy, 0);
        return false;
    }
    ManagerLog("[UPDATE] Lanzando Manager actualizado: %s", path);
    XLaunchNewImage(path, 0);
    SetSnapshotState(ANYLINK_UPDATE_ERROR, "No se pudo relanzar el Manager actualizado");
    InterlockedExchange(&g_pendingLaunch, 0);
    InterlockedExchange(&g_busy, 0);
    return false;
}

static bool FindSelfUpdateStatePath(char* out, size_t outCap) {
    if (!out || outCap < 2u) return false;
    out[0] = '\0';
    char selfPath[260];
    if (GetSelfPath(selfPath, sizeof(selfPath))) {
        char dir[260];
        DirName(selfPath, dir, sizeof(dir));
        char state[260];
        JoinPath(dir, "AnyLink360_update.ini", state, sizeof(state));
        if (FileExists(state)) {
            _snprintf(out, outCap - 1u, "%s", state);
            out[outCap - 1u] = '\0';
            return true;
        }
    }
    for (size_t i = 0; i < sizeof(kManagerCandidates) / sizeof(kManagerCandidates[0]); ++i) {
        char p[260];
        NormalizePath(kManagerCandidates[i], p, sizeof(p));
        char dir[260];
        DirName(p, dir, sizeof(dir));
        char state[260];
        JoinPath(dir, "AnyLink360_update.ini", state, sizeof(state));
        if (FileExists(state)) {
            _snprintf(out, outCap - 1u, "%s", state);
            out[outCap - 1u] = '\0';
            return true;
        }
    }
    static const char* kStates[] = {
        "Hdd1:\\AnyLink360_update.ini",
        "Usb0:\\AnyLink360_update.ini",
        "Usb1:\\AnyLink360_update.ini",
        "Usb2:\\AnyLink360_update.ini",
        "Usb3:\\AnyLink360_update.ini",
        "IntMu:\\AnyLink360_update.ini"
    };
    for (size_t i = 0; i < sizeof(kStates) / sizeof(kStates[0]); ++i) {
        if (FileExists(kStates[i])) {
            _snprintf(out, outCap - 1u, "%s", kStates[i]);
            out[outCap - 1u] = '\0';
            return true;
        }
    }
    return false;
}

bool AnyLinkUpdate_ProcessStagedSelfUpdate(char* message, size_t messageCap) {
    if (message && messageCap > 0u) message[0] = '\0';
    char statePath[260];
    if (!FindSelfUpdateStatePath(statePath, sizeof(statePath))) {
        return true;
    }

    char sourceRaw[260];
    char targetRaw[260];
    char backupRaw[260];
    char sha[65];
    if (!ReadIniValue(statePath, "manager_source", sourceRaw, sizeof(sourceRaw)) ||
        !ReadIniValue(statePath, "manager_target", targetRaw, sizeof(targetRaw)) ||
        !ReadIniValue(statePath, "manager_sha256", sha, sizeof(sha))) {
        DeleteIfExists(statePath);
        return ApplySelfUpdateFailure("Estado de actualizacion del Manager incompleto", message, messageCap);
    }
    char source[260];
    char target[260];
    char backup[260];
    NormalizePath(sourceRaw, source, sizeof(source));
    NormalizePath(targetRaw, target, sizeof(target));
    if (!ReadIniValue(statePath, "manager_backup", backupRaw, sizeof(backupRaw))) {
        _snprintf(backupRaw, sizeof(backupRaw) - 1u, "%s.bak", target);
        backupRaw[sizeof(backupRaw) - 1u] = '\0';
    }
    NormalizePath(backupRaw, backup, sizeof(backup));

    if (!target[0] || SamePath(target, source)) {
        DeleteIfExists(statePath);
        return true;
    }
    ManagerLog("[UPDATE] Aplicando Manager: origen=%s destino=%s backup=%s", source, target, backup);

    char actualSha[65];
    if (!FileExists(source) || !Sha256File(source, actualSha) || _stricmp(actualSha, sha) != 0) {
        DeleteIfExists(statePath);
        return ApplySelfUpdateFailure("SHA256 del Manager descargado no coincide", message, messageCap);
    }

    if (!BackupFile(target, backup, NULL, 0u)) {
        DeleteIfExists(statePath);
        return ApplySelfUpdateFailure("No se pudo crear backup del Manager actual", message, messageCap);
    }
    if (!CopyFileContents(source, target)) {
        if (FileExists(backup)) CopyFileContents(backup, target);
        DeleteIfExists(statePath);
        return ApplySelfUpdateFailure("No se pudo reemplazar el Manager actual", message, messageCap);
    }
    char targetSha[65];
    if (!Sha256File(target, targetSha) || _stricmp(targetSha, sha) != 0) {
        if (FileExists(backup)) CopyFileContents(backup, target);
        DeleteIfExists(statePath);
        return ApplySelfUpdateFailure("SHA256 incorrecto tras actualizar el Manager; backup restaurado",
                                      message, messageCap);
    }

    DeleteIfExists(statePath);
    ManagerLog("[UPDATE] Manager reemplazado en %s; relanzando copia canonica", target);
    XLaunchNewImage(target, 0);
    return ApplySelfUpdateFailure("No se pudo relanzar el Manager actualizado", message, messageCap);
}
