#include "compat.h"
#include "logger.h"
#include "lang.h"
#include "xbox_hooks.h"

#include <stdio.h>
#include <string.h>

#ifdef _XBOX
#include <xtl.h>
extern "C" {
    BOOLEAN __stdcall MmIsAddressValid(PVOID VirtualAddress);
    DWORD   __stdcall XexGetModuleHandle(LPCSTR moduleName, PHANDLE hand);

    typedef struct _ANSI_STRING_COMPAT {
        USHORT Length;
        USHORT MaximumLength;
        PCHAR  Buffer;
    } ANSI_STRING_COMPAT, *PANSI_STRING_COMPAT;

    typedef struct _OBJECT_ATTRIBUTES_COMPAT {
        HANDLE RootDirectory;
        PANSI_STRING_COMPAT ObjectName;
        ULONG Attributes;
    } OBJECT_ATTRIBUTES_COMPAT, *POBJECT_ATTRIBUTES_COMPAT;

    typedef struct _IO_STATUS_BLOCK_COMPAT {
        union {
            LONG Status;
            PVOID Pointer;
        };
        ULONG_PTR Information;
    } IO_STATUS_BLOCK_COMPAT, *PIO_STATUS_BLOCK_COMPAT;

    LONG __stdcall NtCreateFile(
        PHANDLE FileHandle,
        ACCESS_MASK DesiredAccess,
        POBJECT_ATTRIBUTES_COMPAT ObjectAttributes,
        PIO_STATUS_BLOCK_COMPAT IoStatusBlock,
        PLARGE_INTEGER AllocationSize,
        ULONG FileAttributes,
        ULONG ShareAccess,
        ULONG CreateDisposition,
        ULONG CreateOptions);
    LONG __stdcall NtReadFile(
        HANDLE FileHandle, HANDLE Event, PVOID ApcRoutine, PVOID ApcContext,
        PIO_STATUS_BLOCK_COMPAT IoStatusBlock, PVOID Buffer, ULONG Length,
        PLARGE_INTEGER ByteOffset);
    LONG __stdcall NtClose(HANDLE Handle);
    HRESULT __stdcall ObCreateSymbolicLink(PANSI_STRING_COMPAT SymbolicLinkName, PANSI_STRING_COMPAT DeviceName);
}
#endif

namespace {

char g_text[192] = "";
bool g_hasConflict = false;
#ifdef _XBOX
volatile LONG g_usbdSecActive = 0;
#else
bool g_usbdSecActive = false;
#endif
bool g_foreignHid = false;
bool g_scanned = false;
volatile bool g_notified = false;
char g_activeDrive[16] = "";

struct IniDrive {
    const char* name;
    const char* dev0;
    const char* dev1;
};

static const IniDrive kIniDrives[] = {
    { "Hdd1:", "\\Device\\Harddisk0\\Partition1", NULL },
    { "Hdd:",  "\\Device\\Harddisk0\\Partition1", NULL },
    { "Usb0:", "\\Device\\Mass0", NULL },
    { "Usb1:", "\\Device\\Mass1", NULL },
    { "Usb2:", "\\Device\\Mass2", NULL },
    { "Usb3:", "\\Device\\Mass3", NULL },
    { "IntMu:", "\\Device\\BuiltInMuSfc", "\\Device\\BuiltInMuMmcStorage" }
};

static const int kIniDriveCount = static_cast<int>(sizeof(kIniDrives) / sizeof(kIniDrives[0]));

static const char* CompatIniFileName() {
#if defined(ANYLINK_PEERPRESSURE) && ANYLINK_PEERPRESSURE
    return "pploader.ini";
#else
    return "launch.ini";
#endif
}

bool ContainsNoCase(const char* haystack, const char* needle) {
    if (!haystack || !needle || !needle[0]) return false;
    const size_t n = strlen(needle);
    for (const char* p = haystack; *p; ++p) {
        size_t i = 0;
        while (i < n && p[i]) {
            char a = p[i];
            char b = needle[i];
            if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
            if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
            if (a != b) break;
            ++i;
        }
        if (i == n) return true;
    }
    return false;
}

static bool ContainsPluginFileNoCase(const char* line, const char* filename) {
    if (!line || !filename || !filename[0]) return false;
    const size_t n = strlen(filename);
    for (const char* p = line; *p; ++p) {
        if (p != line) {
            const char prev = p[-1];
            if (prev != '\\' && prev != '/' && prev != '=' && prev != ' ' && prev != '\t')
                continue;
        }
        size_t i = 0;
        while (i < n && p[i]) {
            char a = p[i];
            char b = filename[i];
            if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
            if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
            if (a != b) break;
            ++i;
        }
        if (i == n) {
            const char next = p[n];
            if (next == '\0' || next == '\r' || next == '\n' || next == ' ' || next == '\t')
                return true;
        }
    }
    return false;
}

// Un driver HID ajeno compite de verdad por las interfaces. UsbdSecPatch no:
// es un parche de autenticacion del kernel. hiddriver360 y los plugins
// standalone de AmpJack (xw.xex / xa.xex) compiten por GIP/MT76/XInput.
bool IsForeignHidToken(const char* line) {
    // NOTA: "bt360" era el nombre previo del propio plugin AnyLink360, por lo
    // que NO debe marcarse como driver HID ajeno (causaba un falso conflicto al
    // renombrar el plugin a bt360.xex). Solo se marcan drivers HID de terceros.
    return ContainsNoCase(line, "hiddriver") ||
           ContainsNoCase(line, "hid_filter") ||
           ContainsNoCase(line, "hidfilter") ||
           ContainsNoCase(line, "usbhid") ||
           ContainsNoCase(line, "xboxhid") ||
           ContainsPluginFileNoCase(line, "xw.xex") ||
           ContainsPluginFileNoCase(line, "xa.xex");
}

bool ScanIniText(char* text, char* otherPlugin, int otherSize) {
    if (!text) return false;
    bool found = false;
    char* cursor = text;
    while (cursor && *cursor) {
        char* line = cursor;
        char* nl = strchr(cursor, '\n');
        if (nl) {
            *nl = '\0';
            cursor = nl + 1;
        } else {
            cursor = NULL;
        }
        char* cr = strchr(line, '\r');
        if (cr) *cr = '\0';

        char* trim = line;
        while (*trim == ' ' || *trim == '\t') ++trim;
        if (*trim == '\0' || *trim == ';' || *trim == '#' || *trim == '\r' || *trim == '\n') continue;
        if (!IsForeignHidToken(trim)) continue;
        // Quedarse con el nombre del plugin (ultimo tramo tras '\' o '/').
        char* base = line;
        for (char* p = line; *p; ++p) {
            if (*p == '\\' || *p == '/') base = p + 1;
        }
        char* nl2 = strchr(base, '\r');
        if (!nl2) nl2 = strchr(base, '\n');
        if (nl2) *nl2 = '\0';
        // Recortar espacios finales.
        size_t len = strlen(base);
        while (len > 0 && (base[len - 1] == ' ' || base[len - 1] == '\t')) {
            base[--len] = '\0';
        }
        if (base[0] != '\0') {
            _snprintf(otherPlugin, otherSize - 1, "%s", base);
            otherPlugin[otherSize - 1] = '\0';
            found = true;
        }
    }
    return found;
}

#ifdef _XBOX
static bool ReadIniNtPath(const char* ntPath, char* outBuf, int cap, int* outLen) {
    if (!ntPath || !outBuf || cap <= 1) return false;
    bool ok = false;
    __try {
        char path[260];
        _snprintf(path, sizeof(path), "%s", ntPath);
        path[sizeof(path) - 1] = '\0';
        ANSI_STRING_COMPAT objName = { static_cast<USHORT>(strlen(path)),
                                       static_cast<USHORT>(strlen(path) + 1u), path };
        OBJECT_ATTRIBUTES_COMPAT objAttr = { NULL, &objName, 0x40u };
        IO_STATUS_BLOCK_COMPAT ios;
        memset(&ios, 0, sizeof(ios));
        HANDLE hFile = NULL;
        // FILE_READ_DATA | SYNCHRONIZE, FILE_OPEN, FILE_SYNCHRONOUS_IO_NONALERT
        LONG st = NtCreateFile(&hFile, 0x00100001u, &objAttr, &ios, NULL,
                               FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               1u, 0x20u);
        if (st == 0 && hFile != NULL) {
            LARGE_INTEGER off;
            off.HighPart = 0;
            off.LowPart = 0;
            memset(&ios, 0, sizeof(ios));
            LONG rst = NtReadFile(hFile, NULL, NULL, NULL, &ios, outBuf,
                                  static_cast<ULONG>(cap - 1), &off);
            // STATUS_END_OF_FILE = 0xC0000011; un archivo vacio es valido.
            if (rst == 0 || rst == static_cast<LONG>(0xC0000011)) {
                int len = (rst == 0) ? static_cast<int>(ios.Information) : 0;
                if (len < 0) len = 0;
                if (len >= cap) len = cap - 1;
                outBuf[len] = '\0';
                if (outLen) *outLen = len;
                ok = true;
            }
            NtClose(hFile);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return ok;
}

static void EnsureDriveLetterAlias(const char* driveName, const char* devicePath) {
    if (!driveName || !devicePath) return;
    __try {
        char linkBuf[32];
        char sysBuf[40];
        char devBuf[64];
        _snprintf(linkBuf, sizeof(linkBuf), "\\??\\%s", driveName);
        _snprintf(sysBuf, sizeof(sysBuf), "\\System??\\%s", driveName);
        _snprintf(devBuf, sizeof(devBuf), "%s", devicePath);
        ANSI_STRING_COMPAT linkStr = { static_cast<USHORT>(strlen(linkBuf)),
                                       static_cast<USHORT>(strlen(linkBuf) + 1u), linkBuf };
        ANSI_STRING_COMPAT sysStr = { static_cast<USHORT>(strlen(sysBuf)),
                                      static_cast<USHORT>(strlen(sysBuf) + 1u), sysBuf };
        ANSI_STRING_COMPAT devStr = { static_cast<USHORT>(strlen(devBuf)),
                                      static_cast<USHORT>(strlen(devBuf) + 1u), devBuf };
        ObCreateSymbolicLink(&linkStr, &devStr);
        ObCreateSymbolicLink(&sysStr, &devStr);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}
#endif

static bool LoadIniFromDrive(const char* driveName, const IniDrive& drive, const char* fileName,
                             char* outBuf, int cap, int* outLen) {
    if (outLen) *outLen = 0;
    if (outBuf && cap > 0) outBuf[0] = '\0';
#ifdef _XBOX
    // 1) Ruta con letra de unidad (creando el alias si falta).
    const char* devs[2] = { drive.dev0, drive.dev1 };
    for (int d = 0; d < 2; ++d) {
        if (!devs[d]) continue;
        EnsureDriveLetterAlias(driveName, devs[d]);
        char aliasPath[260];
        _snprintf(aliasPath, sizeof(aliasPath), "%s\\%s", driveName, fileName);
        aliasPath[sizeof(aliasPath) - 1] = '\0';
        FILE* f = fopen(aliasPath, "rb");
        if (f) {
            const size_t got = fread(outBuf, 1u, static_cast<size_t>(cap - 1), f);
            fclose(f);
            outBuf[got] = '\0';
            if (outLen) *outLen = static_cast<int>(got);
            return true;
        }
    }
    // 2) Ruta NT nativa (\Device\...) como fallback en arranque temprano.
    for (int d = 0; d < 2; ++d) {
        if (!devs[d]) continue;
        char ntPath[260];
        _snprintf(ntPath, sizeof(ntPath), "%s\\%s", devs[d], fileName);
        ntPath[sizeof(ntPath) - 1] = '\0';
        if (ReadIniNtPath(ntPath, outBuf, cap, outLen)) {
            return true;
        }
    }
#else
    (void)driveName; (void)drive;
    FILE* f = fopen(fileName, "rb");
    if (f) {
        const size_t got = fread(outBuf, 1u, static_cast<size_t>(cap - 1), f);
        fclose(f);
        outBuf[got] = '\0';
        if (outLen) *outLen = static_cast<int>(got);
        return true;
    }
#endif
    return false;
}

bool UsbdSecPatchActive() {
#ifdef _XBOX
    __try {
        void* p = ResolveModuleExport("xboxkrnl.exe", 745u); // UsbdIsDeviceAuthenticated
        if (!p || !MmIsAddressValid(p)) return false;
        const u32* code = reinterpret_cast<const u32*>(p);
        // Parche tipico: li r3,1 ; blr
        return (code[0] == 0x38600001u && code[1] == 0x4E800020u);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
#else
    return false;
#endif
}

int FindDriveIndexByName(const char* name) {
    if (!name || !name[0]) return -1;
    for (int i = 0; i < kIniDriveCount; ++i) {
        if (_stricmp(kIniDrives[i].name, name) == 0) return i;
    }
    return -1;
}

} // namespace

void Compat_SetActiveDir(const char* appsDir) {
    g_activeDrive[0] = '\0';
    if (!appsDir || !appsDir[0]) return;
    if (strncmp(appsDir, "Hdd1:", 5) == 0) _snprintf(g_activeDrive, sizeof(g_activeDrive), "Hdd1:");
    else if (strncmp(appsDir, "Hdd:", 4) == 0) _snprintf(g_activeDrive, sizeof(g_activeDrive), "Hdd:");
    else if (strncmp(appsDir, "Usb0:", 5) == 0) _snprintf(g_activeDrive, sizeof(g_activeDrive), "Usb0:");
    else if (strncmp(appsDir, "Usb1:", 5) == 0) _snprintf(g_activeDrive, sizeof(g_activeDrive), "Usb1:");
    else if (strncmp(appsDir, "Usb2:", 5) == 0) _snprintf(g_activeDrive, sizeof(g_activeDrive), "Usb2:");
    else if (strncmp(appsDir, "Usb3:", 5) == 0) _snprintf(g_activeDrive, sizeof(g_activeDrive), "Usb3:");
    else if (strncmp(appsDir, "IntMu:", 6) == 0) _snprintf(g_activeDrive, sizeof(g_activeDrive), "IntMu:");
    else if (strstr(appsDir, "Harddisk0") != NULL) _snprintf(g_activeDrive, sizeof(g_activeDrive), "Hdd1:");
    else if (strstr(appsDir, "Mass3") != NULL) _snprintf(g_activeDrive, sizeof(g_activeDrive), "Usb3:");
    else if (strstr(appsDir, "Mass2") != NULL) _snprintf(g_activeDrive, sizeof(g_activeDrive), "Usb2:");
    else if (strstr(appsDir, "Mass1") != NULL) _snprintf(g_activeDrive, sizeof(g_activeDrive), "Usb1:");
    else if (strstr(appsDir, "Mass0") != NULL) _snprintf(g_activeDrive, sizeof(g_activeDrive), "Usb0:");
    else if (strstr(appsDir, "BuiltInMu") != NULL) _snprintf(g_activeDrive, sizeof(g_activeDrive), "IntMu:");
    g_activeDrive[sizeof(g_activeDrive) - 1] = '\0';
}

bool Compat_Scan() {
    if (g_scanned) return g_hasConflict;
    g_scanned = true;
    g_text[0] = '\0';
    g_hasConflict = false;
    g_foreignHid = false;
    Compat_SetUsbdSecPatchActive(false);

    // 1) Parche integrado de XeUnshackle: informativo, compatible.
    const bool secActive = UsbdSecPatchActive();
    Compat_SetUsbdSecPatchActive(secActive);

    // 2) Driver HID ajeno declarado en launch.ini (o pploader.ini en la variante
    //    Peer Pressure). Se comprueba la unidad activa primero y luego todas las
    //    unidades estándar, con letra de unidad y fallback NT nativo.
    char iniPlugin[64];
    iniPlugin[0] = '\0';
    const char* iniFileName = CompatIniFileName();
    const int activeIdx = FindDriveIndexByName(g_activeDrive);
    char iniSource[96] = "-";
    bool iniRead = false;

    static char s_iniBuf[32768];
    for (int pass = 0; pass < kIniDriveCount && !iniRead; ++pass) {
        int idx = pass;
        if (pass == 0 && activeIdx >= 0) {
            idx = activeIdx;
        } else if (activeIdx >= 0) {
            if (pass <= activeIdx) idx = pass - 1;
            if (idx < 0 || idx == activeIdx) continue;
        }
        if (idx < 0 || idx >= kIniDriveCount) continue;
        const IniDrive& drv = kIniDrives[idx];
        int len = 0;
        if (LoadIniFromDrive(drv.name, drv, iniFileName, s_iniBuf, sizeof(s_iniBuf), &len)) {
            iniRead = true;
            _snprintf(iniSource, sizeof(iniSource), "%s\\%s", drv.name, iniFileName);
            iniSource[sizeof(iniSource) - 1] = '\0';
            const bool foreign = ScanIniText(s_iniBuf, iniPlugin, sizeof(iniPlugin));
            if (foreign) {
                g_foreignHid = true;
                g_hasConflict = true;
            }
        }
    }

    if (g_foreignHid) {
#if defined(ANYLINK_PEERPRESSURE) && ANYLINK_PEERPRESSURE
        const char* conflictIni = "pploader.ini";
#else
        const char* conflictIni = "launch.ini";
#endif
        _snprintf(g_text, sizeof(g_text) - 1,
                  "Conflicting HID driver active: %s. Remove it from %s and reboot.", iniPlugin, conflictIni);
        g_text[sizeof(g_text) - 1] = '\0';
    } else if (secActive) {
        _snprintf(g_text, sizeof(g_text) - 1,
                  "XeUnshackle: built-in UsbdSecPatch active (compatible).");
        g_text[sizeof(g_text) - 1] = '\0';
    } else {
        _snprintf(g_text, sizeof(g_text) - 1, "No conflicting HID drivers detected.");
        g_text[sizeof(g_text) - 1] = '\0';
    }

    LogInfo("[COMPAT] authPatch=%d foreignHid=%d ini=%s",
            secActive ? 1 : 0, g_foreignHid ? 1 : 0, iniSource);
    if (g_hasConflict) {
        LogInfo("[COMPAT] %s", g_text);
    } else if (secActive) {
        LogInfo("[COMPAT] XeUnshackle/UsbdSecPatch integrado: compatible "
                "(XInput nativo para mandos Xbox; HID/BT para el resto).");
    } else {
        LogInfo("[COMPAT] Sin conflictos conocidos.");
    }
    return g_hasConflict;
}

bool Compat_HasConflict() {
    return g_hasConflict;
}

bool Compat_HasForeignHidDriver() {
    return g_foreignHid;
}

bool Compat_IsModuleLoaded(const char* moduleName) {
#ifdef _XBOX
    if (!moduleName || moduleName[0] == '\0') return false;
    HANDLE h = NULL;
    return (XexGetModuleHandle(moduleName, &h) >= 0 && h != NULL);
#else
    (void)moduleName;
    return false;
#endif
}

bool Compat_IsUsbdSecPatchActive() {
#ifdef _XBOX
    return InterlockedCompareExchange(&g_usbdSecActive, 0, 0) != 0;
#else
    return g_usbdSecActive;
#endif
}

void Compat_SetUsbdSecPatchActive(bool active) {
#ifdef _XBOX
    InterlockedExchange(&g_usbdSecActive, active ? 1 : 0);
#else
    g_usbdSecActive = active;
#endif
}

const char* Compat_GetText() {
    return g_text;
}

void Compat_NotifyOnce() {
    // Solo avisar si hay un driver HID ajeno real. El parche integrado de
    // XeUnshackle es compatible y no debe generar ningun aviso al arrancar.
    if (!g_hasConflict || g_notified) return;
    g_notified = true;
    ShowConsoleNotification(LT(LT_CONFLICT));
}
