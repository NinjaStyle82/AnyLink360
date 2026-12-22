#pragma once

// Editor puro y sin dependencias de plataforma para launch.ini (DashLaunch) y
// pploader.ini (Peer Pressure). Compartido entre el instalador integrado del
// Manager y las pruebas unitarias de host.

#include <stddef.h>
#include <stdio.h>
#include <string.h>

struct LaunchIniSlotInfo {
    char value[192];
    bool isEmpty;
    bool isConflict;
    bool isAnyLink;
};

struct LaunchIniSlots {
    LaunchIniSlotInfo slots[5];
    char              defaultPath[192];
    bool              hasDefault;
    bool              fileFound;
};

inline int LaunchIni_ToLowerAscii(int c) {
    if (c >= 'A' && c <= 'Z') return c + ('a' - 'A');
    return c;
}

inline bool LaunchIni_ContainsNoCase(const char* haystack, const char* needle) {
    if (!haystack || !needle || !needle[0]) return false;
    const size_t n = strlen(needle);
    for (const char* p = haystack; *p; ++p) {
        size_t i = 0;
        while (i < n && p[i] != '\0' &&
               LaunchIni_ToLowerAscii(static_cast<unsigned char>(p[i])) ==
               LaunchIni_ToLowerAscii(static_cast<unsigned char>(needle[i]))) {
            ++i;
        }
        if (i == n) return true;
    }
    return false;
}

inline bool LaunchIni_EqualsNoCase(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *b) {
        if (LaunchIni_ToLowerAscii(static_cast<unsigned char>(*a)) !=
            LaunchIni_ToLowerAscii(static_cast<unsigned char>(*b))) {
            return false;
        }
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

inline void LaunchIni_TrimCopy(const char* src, size_t srcLen, char* dst, size_t dstCap) {
    if (!dst || dstCap == 0u) return;
    dst[0] = '\0';
    if (!src) return;
    size_t start = 0u;
    while (start < srcLen && (src[start] == ' ' || src[start] == '\t' ||
                              src[start] == '\r' || src[start] == '\n')) {
        ++start;
    }
    size_t end = srcLen;
    while (end > start && (src[end - 1u] == ' ' || src[end - 1u] == '\t' ||
                           src[end - 1u] == '\r' || src[end - 1u] == '\n')) {
        --end;
    }
    size_t n = end - start;
    if (n >= dstCap) n = dstCap - 1u;
    if (n > 0u) memcpy(dst, src + start, n);
    dst[n] = '\0';
}

inline bool LaunchIni_IsAnyLinkPlugin(const char* value) {
    if (!value || !value[0]) return false;
    return LaunchIni_ContainsNoCase(value, "AnyLink360");
}

inline bool LaunchIni_IsConflictingPlugin(const char* value) {
    if (!value || !value[0]) return false;
    if (LaunchIni_IsAnyLinkPlugin(value)) return false;
    static const char* const kConflicts[] = {
        "usbdsecpatch",
        "hiddriver",
        "bt360",
        "blue360",
        "bt_plugin",
        "xinputcapspatch",
        "netusb360",
        "usbnet360",
        "cusbenet",
        "usbenet",
        "ampjack",
        "usb_audio",
        "usbaudio",
        "xbaudio",
        "xbox360bt",
        "\\xw.xex",
        "\\xa.xex",
        "/xw.xex",
        "/xa.xex"
    };
    for (size_t i = 0; i < sizeof(kConflicts) / sizeof(kConflicts[0]); ++i) {
        if (LaunchIni_ContainsNoCase(value, kConflicts[i])) return true;
    }
    if (LaunchIni_EqualsNoCase(value, "xw.xex") || LaunchIni_EqualsNoCase(value, "xa.xex")) {
        return true;
    }
    return false;
}

inline const char* LaunchIni_ConflictLabel(const char* value) {
    if (!value || !value[0]) return "";
    if (LaunchIni_ContainsNoCase(value, "blue360") || LaunchIni_ContainsNoCase(value, "bt360") ||
        LaunchIni_ContainsNoCase(value, "bt_plugin") || LaunchIni_ContainsNoCase(value, "xbox360bt")) {
        return "Blue360/BT360";
    }
    if (LaunchIni_ContainsNoCase(value, "usbdsecpatch")) return "UsbdSecPatch";
    if (LaunchIni_ContainsNoCase(value, "hiddriver")) return "hiddriver360";
    if (LaunchIni_ContainsNoCase(value, "xinputcapspatch")) return "XInputCapsPatch";
    if (LaunchIni_ContainsNoCase(value, "netusb360") || LaunchIni_ContainsNoCase(value, "usbnet360")) return "NetUsb360";
    if (LaunchIni_ContainsNoCase(value, "cusbenet") || LaunchIni_ContainsNoCase(value, "usbenet")) return "CUsbEnet";
    if (LaunchIni_ContainsNoCase(value, "ampjack") ||
        LaunchIni_ContainsNoCase(value, "\\xw.xex") || LaunchIni_ContainsNoCase(value, "\\xa.xex") ||
        LaunchIni_EqualsNoCase(value, "xw.xex") || LaunchIni_EqualsNoCase(value, "xa.xex")) {
        return "AmpJack";
    }
    if (LaunchIni_ContainsNoCase(value, "usb_audio") || LaunchIni_ContainsNoCase(value, "usbaudio") ||
        LaunchIni_ContainsNoCase(value, "xbaudio")) {
        return "USB Audio";
    }
    return LaunchIni_IsConflictingPlugin(value) ? "Conflict" : "";
}

struct HackDetectSignals {
    unsigned long activePluginVariant; // 0=none, 1=RGH, 2=XE, 3=PeerPressure
    bool modulePploaderLoaded;
    bool moduleXeUnshackleLoaded;
    bool filePpLoaderExists;
    bool fileXeUnshackleOnUsb;
    bool fileUsbLaunchIniExists;
    bool fileHddLaunchIniExists;
};

// Deteccion inteligente del hack de la Xbox 360 (solo lectura, determinista):
// Devuelve 0 = RGH/JTAG/RGH3, 1 = ABadAvatar+XeUnshackle, 2 = Peer Pressure+pploader.
inline int LaunchIni_DetectHackFromSignals(const HackDetectSignals& s, bool* outHighConfidence) {
    if (outHighConfidence) *outHighConfidence = true;
    if (s.activePluginVariant == 3u || s.modulePploaderLoaded || s.filePpLoaderExists) {
        return 2;
    }
    if (s.activePluginVariant == 2u || s.moduleXeUnshackleLoaded || s.fileXeUnshackleOnUsb) {
        return 1;
    }
    if (s.activePluginVariant == 1u) {
        return 0;
    }
    if (s.fileUsbLaunchIniExists && !s.fileHddLaunchIniExists) {
        return 1;
    }
    if (s.fileHddLaunchIniExists) {
        return 0;
    }
    if (outHighConfidence) *outHighConfidence = false;
    return 0;
}

inline unsigned long LaunchIni_ParseSemVer(const char* str) {
    if (!str || !str[0]) return 0u;
    const char* p = str;
    if (*p == 'v' || *p == 'V') ++p;
    unsigned long parts[3] = { 0u, 0u, 0u };
    int idx = 0;
    while (*p && idx < 3) {
        if (*p >= '0' && *p <= '9') {
            parts[idx] = parts[idx] * 10u + static_cast<unsigned long>(*p - '0');
            if (parts[idx] > 255u) parts[idx] = 255u;
        } else if (*p == '.') {
            ++idx;
        } else {
            break;
        }
        ++p;
    }
    return (parts[0] << 16) | (parts[1] << 8) | parts[2];
}

inline bool LaunchIni_IsNewerVersion(unsigned long remoteVer,
                                        unsigned long localMgrVer,
                                        bool pluginActive,
                                        unsigned long localPluginVer) {
    if (remoteVer == 0u) return false;
    if (remoteVer > localMgrVer) return true;
    if (pluginActive && localPluginVer != 0u && remoteVer > localPluginVer) return true;
    return false;
}

// Nueva revision de la MISMA version (5.2.0 -> 5.2.0 con otro build=).
// update.txt publica el build exacto (YYYYMMDD-HHMM+hash8); si difiere del
// build del Manager actual, hay una actualizacion pendiente aunque la version
// numerica sea identica.
inline bool LaunchIni_IsSameVersionNewRevision(unsigned long remoteVer,
                                               unsigned long localMgrVer,
                                               const char* remoteBuild,
                                               const char* localBuild) {
    if (remoteVer == 0u || remoteVer != localMgrVer) return false;
    if (!remoteBuild || !remoteBuild[0] || !localBuild || !localBuild[0]) return false;
    return strcmp(remoteBuild, localBuild) != 0;
}

inline int LaunchIni_ParsePluginSlotKey(const char* key) {
    if (!key) return 0;
    if (LaunchIni_EqualsNoCase(key, "plugin1")) return 1;
    if (LaunchIni_EqualsNoCase(key, "plugin2")) return 2;
    if (LaunchIni_EqualsNoCase(key, "plugin3")) return 3;
    if (LaunchIni_EqualsNoCase(key, "plugin4")) return 4;
    if (LaunchIni_EqualsNoCase(key, "plugin5")) return 5;
    return 0;
}

inline void LaunchIni_ParseSlots(const char* text, LaunchIniSlots& out) {
    memset(&out, 0, sizeof(out));
    for (int i = 0; i < 5; ++i) out.slots[i].isEmpty = true;
    if (!text) return;
    out.fileFound = true;

    char section[64];
    section[0] = '\0';
    const char* p = text;
    while (*p) {
        const char* nl = strchr(p, '\n');
        const size_t lineLen = nl ? static_cast<size_t>(nl - p) : strlen(p);
        char line[256];
        LaunchIni_TrimCopy(p, lineLen, line, sizeof(line));
        if (line[0] == '[' && strlen(line) >= 2u) {
            const char* close = strchr(line, ']');
            if (close) {
                LaunchIni_TrimCopy(line + 1, static_cast<size_t>(close - (line + 1)),
                                   section, sizeof(section));
            }
        } else if (line[0] != '\0' && line[0] != ';' && line[0] != '#') {
            const char* eq = strchr(line, '=');
            if (eq) {
                char key[64];
                char val[192];
                LaunchIni_TrimCopy(line, static_cast<size_t>(eq - line), key, sizeof(key));
                LaunchIni_TrimCopy(eq + 1, strlen(eq + 1), val, sizeof(val));
                if (LaunchIni_EqualsNoCase(section, "Plugins")) {
                    const int slot = LaunchIni_ParsePluginSlotKey(key);
                    if (slot >= 1 && slot <= 5) {
                        LaunchIniSlotInfo& info = out.slots[slot - 1];
                        _snprintf(info.value, sizeof(info.value) - 1u, "%s", val);
                        info.value[sizeof(info.value) - 1u] = '\0';
                        info.isEmpty = (val[0] == '\0');
                        info.isAnyLink = LaunchIni_IsAnyLinkPlugin(val);
                        info.isConflict = LaunchIni_IsConflictingPlugin(val);
                    }
                } else if (LaunchIni_EqualsNoCase(section, "Paths") &&
                           LaunchIni_EqualsNoCase(key, "Default") && val[0] != '\0') {
                    _snprintf(out.defaultPath, sizeof(out.defaultPath) - 1u, "%s", val);
                    out.defaultPath[sizeof(out.defaultPath) - 1u] = '\0';
                    out.hasDefault = true;
                }
            }
        }
        if (!nl) break;
        p = nl + 1;
    }
}

inline bool LaunchIni_Append(char* out, size_t outCap, size_t& pos, const char* s, size_t n) {
    if (!out || pos + n + 1u > outCap) return false;
    if (n > 0u) memcpy(out + pos, s, n);
    pos += n;
    out[pos] = '\0';
    return true;
}

inline bool LaunchIni_AppendStr(char* out, size_t outCap, size_t& pos, const char* s) {
    return LaunchIni_Append(out, outCap, pos, s, strlen(s));
}

// Edita launch.ini preservando todas las secciones y lineas ajenas (incluido
// [Paths] Default = Aurora).
// preferredSlot: 0 = automatico (reutiliza AnyLink existente o primer hueco),
//                1..5 = slot explicito elegido por el usuario.
inline bool LaunchIni_Edit(const char* existingText,
                           const char* pluginPathValue,
                           int preferredSlot,
                           bool removeConflicts,
                           char* outText,
                           size_t outCap,
                           int* outChosenSlot,
                           int* outConflictsRemoved) {
    if (!pluginPathValue || !pluginPathValue[0] || !outText || outCap < 128u) return false;
    if (preferredSlot < 0 || preferredSlot > 5) return false;
    outText[0] = '\0';
    if (outChosenSlot) *outChosenSlot = 0;
    if (outConflictsRemoved) *outConflictsRemoved = 0;

    LaunchIniSlots parsed;
    if (existingText && existingText[0]) {
        LaunchIni_ParseSlots(existingText, parsed);
    } else {
        memset(&parsed, 0, sizeof(parsed));
        for (int i = 0; i < 5; ++i) parsed.slots[i].isEmpty = true;
    }

    char finalSlots[5][192];
    int conflictsRemoved = 0;
    int existingAnyLinkSlot = 0;
    for (int i = 0; i < 5; ++i) {
        finalSlots[i][0] = '\0';
        if (parsed.slots[i].isAnyLink) {
            if (existingAnyLinkSlot == 0) existingAnyLinkSlot = i + 1;
            // Limpiar duplicados viejos de AnyLink; el slot definitivo se asigna abajo.
            finalSlots[i][0] = '\0';
        } else if (removeConflicts && parsed.slots[i].isConflict) {
            ++conflictsRemoved;
            finalSlots[i][0] = '\0';
        } else {
            _snprintf(finalSlots[i], sizeof(finalSlots[i]) - 1u, "%s", parsed.slots[i].value);
            finalSlots[i][sizeof(finalSlots[i]) - 1u] = '\0';
        }
    }

    int chosenSlot = 0;
    if (preferredSlot >= 1 && preferredSlot <= 5) {
        chosenSlot = preferredSlot;
    } else if (existingAnyLinkSlot >= 1 && existingAnyLinkSlot <= 5) {
        chosenSlot = existingAnyLinkSlot;
    } else {
        for (int i = 0; i < 5; ++i) {
            if (finalSlots[i][0] == '\0') {
                chosenSlot = i + 1;
                break;
            }
        }
    }
    if (chosenSlot < 1 || chosenSlot > 5) {
        // Todos los slots ocupados por plugins no conflictivos en modo auto: fail-closed.
        return false;
    }

    _snprintf(finalSlots[chosenSlot - 1], sizeof(finalSlots[chosenSlot - 1]) - 1u, "%s", pluginPathValue);
    finalSlots[chosenSlot - 1][sizeof(finalSlots[chosenSlot - 1]) - 1u] = '\0';

    if (outChosenSlot) *outChosenSlot = chosenSlot;
    if (outConflictsRemoved) *outConflictsRemoved = conflictsRemoved;

    size_t pos = 0u;
    if (!existingText || !existingText[0]) {
        if (!LaunchIni_AppendStr(outText, outCap, pos, "[Plugins]\r\n")) return false;
        for (int i = 0; i < 5; ++i) {
            char buf[224];
            _snprintf(buf, sizeof(buf) - 1u, "plugin%d = %s\r\n", i + 1, finalSlots[i]);
            buf[sizeof(buf) - 1u] = '\0';
            if (!LaunchIni_AppendStr(outText, outCap, pos, buf)) return false;
        }
        return true;
    }

    bool sawPluginsSection = false;
    bool inPluginsSection = false;
    bool writtenSlot[5] = { false, false, false, false, false };

    const char* p = existingText;
    while (*p) {
        const char* nl = strchr(p, '\n');
        const size_t rawLen = nl ? static_cast<size_t>(nl - p) : strlen(p);
        size_t cleanLen = rawLen;
        if (cleanLen > 0u && p[cleanLen - 1u] == '\r') --cleanLen;

        char trimmed[256];
        LaunchIni_TrimCopy(p, cleanLen, trimmed, sizeof(trimmed));

        if (trimmed[0] == '[' && strchr(trimmed, ']') != NULL) {
            if (inPluginsSection) {
                for (int i = 0; i < 5; ++i) {
                    if (!writtenSlot[i]) {
                        char buf[224];
                        _snprintf(buf, sizeof(buf) - 1u, "plugin%d = %s\r\n", i + 1, finalSlots[i]);
                        buf[sizeof(buf) - 1u] = '\0';
                        if (!LaunchIni_AppendStr(outText, outCap, pos, buf)) return false;
                        writtenSlot[i] = true;
                    }
                }
            }
            const char* close = strchr(trimmed, ']');
            char secName[64];
            LaunchIni_TrimCopy(trimmed + 1, static_cast<size_t>(close - (trimmed + 1)),
                               secName, sizeof(secName));
            inPluginsSection = LaunchIni_EqualsNoCase(secName, "Plugins");
            if (inPluginsSection) sawPluginsSection = true;

            if (!LaunchIni_Append(outText, outCap, pos, p, cleanLen)) return false;
            if (!LaunchIni_AppendStr(outText, outCap, pos, "\r\n")) return false;
        } else if (inPluginsSection && trimmed[0] != '\0' && trimmed[0] != ';' && trimmed[0] != '#') {
            const char* eq = strchr(trimmed, '=');
            int slot = 0;
            if (eq) {
                char key[64];
                LaunchIni_TrimCopy(trimmed, static_cast<size_t>(eq - trimmed), key, sizeof(key));
                slot = LaunchIni_ParsePluginSlotKey(key);
            }
            if (slot >= 1 && slot <= 5) {
                if (!writtenSlot[slot - 1]) {
                    char buf[224];
                    _snprintf(buf, sizeof(buf) - 1u, "plugin%d = %s\r\n", slot, finalSlots[slot - 1]);
                    buf[sizeof(buf) - 1u] = '\0';
                    if (!LaunchIni_AppendStr(outText, outCap, pos, buf)) return false;
                    writtenSlot[slot - 1] = true;
                }
            } else {
                if (!LaunchIni_Append(outText, outCap, pos, p, cleanLen)) return false;
                if (!LaunchIni_AppendStr(outText, outCap, pos, "\r\n")) return false;
            }
        } else {
            if (!LaunchIni_Append(outText, outCap, pos, p, cleanLen)) return false;
            if (!LaunchIni_AppendStr(outText, outCap, pos, "\r\n")) return false;
        }

        if (!nl) break;
        p = nl + 1;
    }

    if (inPluginsSection) {
        for (int i = 0; i < 5; ++i) {
            if (!writtenSlot[i]) {
                char buf[224];
                _snprintf(buf, sizeof(buf) - 1u, "plugin%d = %s\r\n", i + 1, finalSlots[i]);
                buf[sizeof(buf) - 1u] = '\0';
                if (!LaunchIni_AppendStr(outText, outCap, pos, buf)) return false;
                writtenSlot[i] = true;
            }
        }
    } else if (!sawPluginsSection) {
        if (pos > 0u && outText[pos - 1u] != '\n') {
            if (!LaunchIni_AppendStr(outText, outCap, pos, "\r\n")) return false;
        }
        if (!LaunchIni_AppendStr(outText, outCap, pos, "\r\n[Plugins]\r\n")) return false;
        for (int i = 0; i < 5; ++i) {
            char buf[224];
            _snprintf(buf, sizeof(buf) - 1u, "plugin%d = %s\r\n", i + 1, finalSlots[i]);
            buf[sizeof(buf) - 1u] = '\0';
            if (!LaunchIni_AppendStr(outText, outCap, pos, buf)) return false;
        }
    }

    return true;
}

// Edita pploader.ini (Peer Pressure): una ruta de plugin por linea.
inline bool PpLoaderIni_Edit(const char* existingText,
                             const char* pluginPathLine,
                             bool removeConflicts,
                             char* outText,
                             size_t outCap,
                             int* outConflictsRemoved) {
    if (!pluginPathLine || !pluginPathLine[0] || !outText || outCap < 64u) return false;
    outText[0] = '\0';
    if (outConflictsRemoved) *outConflictsRemoved = 0;

    size_t pos = 0u;
    int conflictsRemoved = 0;
    if (existingText && existingText[0]) {
        const char* p = existingText;
        while (*p) {
            const char* nl = strchr(p, '\n');
            const size_t rawLen = nl ? static_cast<size_t>(nl - p) : strlen(p);
            size_t cleanLen = rawLen;
            if (cleanLen > 0u && p[cleanLen - 1u] == '\r') --cleanLen;
            char trimmed[256];
            LaunchIni_TrimCopy(p, cleanLen, trimmed, sizeof(trimmed));
            if (trimmed[0] != '\0') {
                if (LaunchIni_IsAnyLinkPlugin(trimmed)) {
                    // Se re-anade una sola vez al final con la ruta canonica.
                } else if (removeConflicts && LaunchIni_IsConflictingPlugin(trimmed)) {
                    ++conflictsRemoved;
                } else {
                    if (!LaunchIni_Append(outText, outCap, pos, p, cleanLen)) return false;
                    if (!LaunchIni_AppendStr(outText, outCap, pos, "\r\n")) return false;
                }
            }
            if (!nl) break;
            p = nl + 1;
        }
    }
    if (!LaunchIni_AppendStr(outText, outCap, pos, pluginPathLine)) return false;
    if (!LaunchIni_AppendStr(outText, outCap, pos, "\r\n")) return false;
    if (outConflictsRemoved) *outConflictsRemoved = conflictsRemoved;
    return true;
}
