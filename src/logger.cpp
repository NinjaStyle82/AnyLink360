#include "logger.h"

#include <stdarg.h>
#include <stdio.h>

#ifdef _XBOX
#include <xtl.h>
typedef void (*XNotifyQueueUI_t)(DWORD dwType, DWORD dwUserIndex, DWORD dwPriority, LPCWSTR pwszStringParam, ULONGLONG qwParam);
extern "C" {
    DWORD   __stdcall XexGetModuleHandle(LPCSTR moduleName, PHANDLE hand);
    DWORD   __stdcall XexGetProcedureAddress(HANDLE hand, DWORD dwOrdinal, PVOID Address);
    BOOLEAN __stdcall MmIsAddressValid(PVOID VirtualAddress);
}
#endif

namespace {
char g_logPath[260] = "";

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
    if (g_logPath[0] == '\0') {
        return;
    }
    char buffer[512];
    _vsnprintf(buffer, sizeof(buffer), fmt, args);
    buffer[sizeof(buffer) - 1] = '\0';

    FILE* f = fopen(g_logPath, "a");
    if (!f) {
        EnsureParentDirs(g_logPath);
        f = fopen(g_logPath, "a");
    }
    if (f) {
#ifdef _XBOX
        // Marca de tiempo (ms desde el arranque) para diagnosticar cuelgues:
        // el ultimo renglon antes de un salto grande senala donde se bloqueo.
        fprintf(f, "[%s] [%lu] %s\n", level, static_cast<unsigned long>(GetTickCount()), buffer);
#else
        fprintf(f, "[%s] %s\n", level, buffer);
#endif
        fflush(f);
        fclose(f);
    }
}
} // namespace

void LogInit(const char* logFilePath) {
    if (!logFilePath || logFilePath[0] == '\0') {
        return;
    }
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
        // Fallback seguro al HDD interno si el directorio primario no pudo abrirse
        FILE* fb = fopen("Hdd:\\AnyLink360.log", "a");
        if (fb) {
            _snprintf(g_logPath, sizeof(g_logPath), "%s", "Hdd:\\AnyLink360.log");
            f = fb;
        }
    }
    if (f) {
        fprintf(f, "\n=== AnyLink 360 Plugin iniciado (Standalone Retail) ===\n");
        fflush(f);
        fclose(f);
    }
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
