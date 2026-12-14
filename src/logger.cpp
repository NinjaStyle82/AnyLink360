#include "logger.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#ifdef _XBOX
#include <xtl.h>
typedef LONG NTSTATUS;
typedef void (*XNotifyQueueUI_t)(DWORD dwType, DWORD dwUserIndex, DWORD dwPriority, LPCWSTR pwszStringParam, ULONGLONG qwParam);

typedef struct _ANSI_STRING_LOG {
    USHORT Length;
    USHORT MaximumLength;
    PCHAR  Buffer;
} ANSI_STRING_LOG, *PANSI_STRING_LOG;

typedef struct _OBJECT_ATTRIBUTES_LOG {
    HANDLE RootDirectory;
    PANSI_STRING_LOG ObjectName;
    ULONG Attributes;
} OBJECT_ATTRIBUTES_LOG, *POBJECT_ATTRIBUTES_LOG;

typedef struct _IO_STATUS_BLOCK_LOG {
    union {
        NTSTATUS Status;
        PVOID Pointer;
    };
    ULONG_PTR Information;
} IO_STATUS_BLOCK_LOG, *PIO_STATUS_BLOCK_LOG;

extern "C" {
    DWORD    __stdcall XexGetModuleHandle(LPCSTR moduleName, PHANDLE hand);
    DWORD    __stdcall XexGetProcedureAddress(HANDLE hand, DWORD dwOrdinal, PVOID Address);
    BOOLEAN  __stdcall MmIsAddressValid(PVOID VirtualAddress);
    HRESULT  __stdcall ObCreateSymbolicLink(PANSI_STRING_LOG SymbolicLinkName, PANSI_STRING_LOG DeviceName);
    NTSTATUS __stdcall NtCreateFile(
        PHANDLE FileHandle,
        ACCESS_MASK DesiredAccess,
        POBJECT_ATTRIBUTES_LOG ObjectAttributes,
        PIO_STATUS_BLOCK_LOG IoStatusBlock,
        PLARGE_INTEGER AllocationSize,
        ULONG FileAttributes,
        ULONG ShareAccess,
        ULONG CreateDisposition,
        ULONG CreateOptions
    );
    NTSTATUS __stdcall NtWriteFile(
        HANDLE FileHandle,
        HANDLE Event,
        PVOID ApcRoutine,
        PVOID ApcContext,
        PIO_STATUS_BLOCK_LOG IoStatusBlock,
        PVOID Buffer,
        ULONG Length,
        PLARGE_INTEGER ByteOffset
    );
    NTSTATUS __stdcall NtClose(HANDLE Handle);
}
#endif

namespace {
char g_logPath[260] = "";
#ifdef _XBOX
CRITICAL_SECTION g_logCs;
volatile LONG    g_logCsState = 0; // 0=uninit, 1=initing, 2=ready

void EnsureLogCriticalSection() {
    if (InterlockedCompareExchange(&g_logCsState, 1, 0) == 0) {
        InitializeCriticalSection(&g_logCs);
        InterlockedExchange(&g_logCsState, 2);
    } else {
        while (InterlockedCompareExchange(&g_logCsState, 0, 0) == 1) {
            Sleep(1);
        }
    }
}

void EnsureLogSymlink(const char* driveName, const char* devPath) {
    char linkBuf[32];
    char devBuf[64];
    _snprintf(linkBuf, sizeof(linkBuf) - 1, "\\??\\%s", driveName);
    linkBuf[sizeof(linkBuf) - 1] = '\0';
    _snprintf(devBuf, sizeof(devBuf) - 1, "%s", devPath);
    devBuf[sizeof(devBuf) - 1] = '\0';
    ANSI_STRING_LOG linkStr = { static_cast<USHORT>(strlen(linkBuf)), static_cast<USHORT>(strlen(linkBuf) + 1u), linkBuf };
    ANSI_STRING_LOG devStr  = { static_cast<USHORT>(strlen(devBuf)),  static_cast<USHORT>(strlen(devBuf) + 1u),  devBuf };
    ObCreateSymbolicLink(&linkStr, &devStr);
}

void EnsureNtDirectory(const char* ntDirPath) {
    if (!ntDirPath || ntDirPath[0] == '\0') return;
    __try {
        char buf[192];
        _snprintf(buf, sizeof(buf) - 1, "%s", ntDirPath);
        buf[sizeof(buf) - 1] = '\0';
        ANSI_STRING_LOG objName = { static_cast<USHORT>(strlen(buf)), static_cast<USHORT>(strlen(buf) + 1u), buf };
        OBJECT_ATTRIBUTES_LOG objAttr = { NULL, &objName, 0x40u };
        IO_STATUS_BLOCK_LOG ios;
        memset(&ios, 0, sizeof(ios));
        HANDLE hDir = NULL;
        // FILE_OPEN_IF = 3, FILE_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT = 0x21
        NTSTATUS st = NtCreateFile(&hDir, 0x00100001u, &objAttr, &ios, NULL,
                                   FILE_ATTRIBUTE_DIRECTORY, 3u, 3u, 0x21u);
        if (st == 0 && hDir != NULL) {
            NtClose(hDir);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

bool TryAppendNtPath(const char* ntFilePath, const char* data, ULONG len) {
    if (!ntFilePath || !data || len == 0u) return false;
    __try {
        char buf[192];
        _snprintf(buf, sizeof(buf) - 1, "%s", ntFilePath);
        buf[sizeof(buf) - 1] = '\0';
        ANSI_STRING_LOG objName = { static_cast<USHORT>(strlen(buf)), static_cast<USHORT>(strlen(buf) + 1u), buf };
        OBJECT_ATTRIBUTES_LOG objAttr = { NULL, &objName, 0x40u };
        IO_STATUS_BLOCK_LOG ios;
        memset(&ios, 0, sizeof(ios));
        HANDLE hFile = NULL;
        // FILE_APPEND_DATA | SYNCHRONIZE = 0x00100004, FILE_OPEN_IF = 3, FILE_SYNCHRONOUS_IO_NONALERT = 0x20
        NTSTATUS st = NtCreateFile(&hFile, 0x00100004u, &objAttr, &ios, NULL,
                                   FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                   3u, 0x20u);
        if (st == 0 && hFile != NULL) {
            LARGE_INTEGER off;
            off.HighPart = -1;
            off.LowPart = 0xFFFFFFFFu; // FILE_WRITE_TO_END_OF_FILE
            memset(&ios, 0, sizeof(ios));
            NTSTATUS wst = NtWriteFile(hFile, NULL, NULL, NULL, &ios, const_cast<char*>(data), len, &off);
            NtClose(hFile);
            return (wst == 0);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return false;
}

bool AppendRawNtLog(const char* data, ULONG len) {
    EnsureNtDirectory("\\Device\\Harddisk0\\Partition1\\Apps");
    EnsureNtDirectory("\\Device\\Harddisk0\\Partition1\\Apps\\AnyLink 360");
    if (TryAppendNtPath("\\Device\\Harddisk0\\Partition1\\Apps\\AnyLink 360\\AnyLink360.log", data, len)) {
        return true;
    }
    EnsureNtDirectory("\\Device\\Mass0\\Apps");
    EnsureNtDirectory("\\Device\\Mass0\\Apps\\AnyLink 360");
    if (TryAppendNtPath("\\Device\\Mass0\\Apps\\AnyLink 360\\AnyLink360.log", data, len)) {
        return true;
    }
    if (TryAppendNtPath("\\Device\\Harddisk0\\Partition1\\AnyLink360.log", data, len)) {
        return true;
    }
    return false;
}
#endif

void EnsureParentDirs(const char* filePath) {
#ifdef _XBOX
    if (!filePath || filePath[0] == '\0') return;
    char dir[260];
    size_t len = strlen(filePath);
    if (len >= sizeof(dir)) len = sizeof(dir) - 1u;
    memcpy(dir, filePath, len);
    dir[len] = '\0';
    for (size_t i = 0; dir[i] != '\0'; ++i) {
        if (dir[i] == '\\' || dir[i] == '/') {
            if (i > 0 && dir[i - 1] == ':') continue; // omitir "Hdd:\"
            const char saved = dir[i];
            dir[i] = '\0';
            CreateDirectoryA(dir, NULL);
            dir[i] = saved;
        }
    }
#else
    (void)filePath;
#endif
}

void WriteLogLine(const char* level, const char* fmt, va_list args) {
    char buffer[512];
    _vsnprintf(buffer, sizeof(buffer), fmt, args);
    buffer[sizeof(buffer) - 1] = '\0';

#ifdef _XBOX
    EnsureLogCriticalSection();
    char lineBuf[600];
    int lineLen = _snprintf(lineBuf, sizeof(lineBuf) - 1, "[%s] [%lu] %s\r\n",
                            level, static_cast<unsigned long>(GetTickCount()), buffer);
    if (lineLen <= 0) return;
    if (lineLen >= static_cast<int>(sizeof(lineBuf))) lineLen = static_cast<int>(sizeof(lineBuf)) - 1;
    lineBuf[lineLen] = '\0';

    EnterCriticalSection(&g_logCs);
    bool wrote = false;
    if (g_logPath[0] != '\0') {
        FILE* f = fopen(g_logPath, "a");
        if (!f) {
            EnsureParentDirs(g_logPath);
            f = fopen(g_logPath, "a");
        }
        if (f) {
            fwrite(lineBuf, 1u, static_cast<size_t>(lineLen), f);
            fflush(f);
            fclose(f);
            wrote = true;
        }
    }
    if (!wrote) {
        AppendRawNtLog(lineBuf, static_cast<ULONG>(lineLen));
    }
    LeaveCriticalSection(&g_logCs);
#else
    if (g_logPath[0] == '\0') return;
    FILE* f = fopen(g_logPath, "a");
    if (f) {
        fprintf(f, "[%s] %s\n", level, buffer);
        fflush(f);
        fclose(f);
    }
#endif
}
} // namespace

void LogInitEarly() {
#ifdef _XBOX
    EnsureLogCriticalSection();
    EnterCriticalSection(&g_logCs);
    EnsureLogSymlink("Hdd1:", "\\Device\\Harddisk0\\Partition1");
    EnsureLogSymlink("Hdd:",  "\\Device\\Harddisk0\\Partition1");
    char banner[128];
    int blen = _snprintf(banner, sizeof(banner) - 1,
                         "\r\n=== AnyLink 360 Plugin boot [%lu] ===\r\n",
                         static_cast<unsigned long>(GetTickCount()));
    if (blen > 0) {
        if (blen >= static_cast<int>(sizeof(banner))) blen = static_cast<int>(sizeof(banner)) - 1;
        AppendRawNtLog(banner, static_cast<ULONG>(blen));
    }
    LeaveCriticalSection(&g_logCs);
#endif
}

void LogInit(const char* logFilePath) {
    if (!logFilePath || logFilePath[0] == '\0') {
        return;
    }
#ifdef _XBOX
    EnsureLogCriticalSection();
    EnterCriticalSection(&g_logCs);
    EnsureLogSymlink("Hdd1:", "\\Device\\Harddisk0\\Partition1");
    EnsureLogSymlink("Hdd:",  "\\Device\\Harddisk0\\Partition1");
#endif
    _snprintf(g_logPath, sizeof(g_logPath), "%s", logFilePath);
    g_logPath[sizeof(g_logPath) - 1] = '\0';
    EnsureParentDirs(g_logPath);

    // Rotacion: si el log supera 256 KB, se archiva y se empieza uno nuevo.
    // Asi los diagnosticos actuales nunca se pierden por un archivo gigante.
    {
        FILE* probe = fopen(g_logPath, "rb");
        if (probe) {
            fseek(probe, 0, SEEK_END);
            const long size = ftell(probe);
            fclose(probe);
            if (size > 262144L) {
                char oldPath[272];
                _snprintf(oldPath, sizeof(oldPath) - 1, "%s.old", g_logPath);
                oldPath[sizeof(oldPath) - 1] = '\0';
                remove(oldPath);
                rename(g_logPath, oldPath);
            }
        }
    }

    FILE* f = fopen(g_logPath, "a");
    if (!f) {
        static const char* const kFallbacks[] = {
            "Hdd1:\\Apps\\AnyLink 360\\AnyLink360.log",
            "Hdd1:\\AnyLink360.log",
            "Hdd:\\AnyLink360.log"
        };
        for (size_t fi = 0; fi < sizeof(kFallbacks) / sizeof(kFallbacks[0]); ++fi) {
            EnsureParentDirs(kFallbacks[fi]);
            FILE* fb = fopen(kFallbacks[fi], "a");
            if (fb) {
                _snprintf(g_logPath, sizeof(g_logPath), "%s", kFallbacks[fi]);
                f = fb;
                break;
            }
        }
    }
    if (f) {
        fprintf(f, "\n=== AnyLink 360 Plugin iniciado (Standalone Retail) ===\n");
        fflush(f);
        fclose(f);
    }
#ifdef _XBOX
    else {
        const char hdr[] = "\r\n=== AnyLink 360 Plugin iniciado (NT fallback) ===\r\n";
        AppendRawNtLog(hdr, static_cast<ULONG>(sizeof(hdr) - 1u));
    }
    LeaveCriticalSection(&g_logCs);
#endif
}

void LogInfo(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    WriteLogLine("INFO", fmt, args);
    va_end(args);
}

void LogError(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    WriteLogLine("ERROR", fmt, args);
    va_end(args);
}

void ShowConsoleNotification(const wchar_t* message) {
#ifdef _XBOX
    if (!message || message[0] == L'\0') {
        return;
    }
    __try {
        HANDLE hXam = NULL;
        if (XexGetModuleHandle("xam.xex", &hXam) == 0 && hXam != NULL) {
            XNotifyQueueUI_t pfnNotify = NULL;
            // Ordinal 656 de xam.xex = XNotifyQueueUI (sin dependencia de xbdm ni JRPC2)
            if (XexGetProcedureAddress(hXam, 656, &pfnNotify) == 0 &&
                pfnNotify != NULL && MmIsAddressValid(reinterpret_cast<PVOID>(pfnNotify))) {
                // XAM puede leer el texto de forma asincrona: copiar a ring estatico.
                static wchar_t s_notifyRing[8][256];
                static volatile LONG s_notifyIdx = 0;
                const LONG idx = InterlockedIncrement(&s_notifyIdx) & 7;
                wchar_t* dst = s_notifyRing[idx];
                int i = 0;
                for (; i < 255 && message[i] != L'\0'; ++i) {
                    dst[i] = message[i];
                }
                dst[i] = L'\0';
                pfnNotify(14, 0xFFu, 2, dst, 0);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        // Nunca permitir que una notificación bloquee o crashee la consola
    }
#else
    (void)message;
#endif
}
