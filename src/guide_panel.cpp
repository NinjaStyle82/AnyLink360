#include "guide_panel.h"
#include "anylink_time.h"
#include "anylink_ipc.h"
#include "config_store.h"
#include "logger.h"
#include "xbox_hooks.h"
#include "xinput_virtual.h"
#include "guide_open_policy.h"
#include "lang.h"

#include <stdio.h>
#include <string.h>

volatile long g_inAnyLinkUi = 0;

#ifdef _XBOX

#include <xtl.h>

extern "C" {
    VOID __cdecl XapiThreadStartup(VOID (__cdecl *StartRoutine)(VOID*), VOID* StartContext);
    DWORD __stdcall ExCreateThread(
        PHANDLE pHandle,
        DWORD dwStackSize,
        LPDWORD lpThreadId,
        PVOID apiThreadStartup,
        LPTHREAD_START_ROUTINE lpStartAddress,
        LPVOID lpParameter,
        DWORD dwCreationFlagsMod
    );
}

namespace {

// ---------------------------------------------------------------------------
// XUI / XAM minimos (solo lo necesario para renombrar la pestana Multimedia).
// ---------------------------------------------------------------------------
static const DWORD XUI_XM_NOTIFY          = 14;
static const DWORD XUI_XM_SET_SHOWSTATE   = 18;
static const DWORD XUI_XM_KEYDOWN         = 36;
static const DWORD XUI_XN_PRESS           = 1;
static const DWORD XUI_XN_SELCHANGED      = 4;
static const DWORD XUI_XM_GET_CURSEL      = 2007;
static const DWORD XUI_XM_GET_SOURCE_TEXT = 2015;
static const DWORD XUI_XM_SET_SOURCE_TEXT = 2016;
static const DWORD XUI_XM_PRESS           = 2021;
static const DWORD XUI_XM_ENTER_TAB       = 2032;

struct XUIMessageInput_Min {
    DWORD dwKeyCode;
    WCHAR wch;
    DWORD dwFlags;
    BYTE  UserIndex;
};

struct XUIMessage_Min {
    DWORD  cbSize;
    DWORD  dwMessage;
    BOOL   bHandled;
    size_t cbData;
    void*  pvData;
};

struct XUINotify_Min {
    DWORD  dwNotify;
    void*  hObjSource;
    size_t cbData;
    void*  pvData;
};

struct XUINotifySelChanged_Min {
    int iItem;
    int iOldItem;
};

struct XUIMessageGetCurSel_Min {
    int   iItem;
    void* hItem;
};

struct XUIMessageShowstate_Min {
    BOOL bShow;
};

struct XUIMessageSourceText_Min {
    int     iItem;
    int     iData;
    BOOL    bItemData;
    LPCWSTR szText;
    float   fPointSizeOverride;
    BOOL    bDisplay;
};

typedef DWORD (*XamShowMessageBoxUI_t)(
    DWORD dwUserIndex, LPCWSTR wszTitle, LPCWSTR wszText, DWORD cButtons,
    LPCWSTR* pwszButtons, DWORD dwFocusButton, DWORD dwFlags,
    MESSAGEBOX_RESULT* pResult, XOVERLAPPED* pOverlapped);
typedef HRESULT (*XuiTextElementSetText_t)(void* hObj, LPCWSTR szText);
typedef LPCWSTR (*XuiTextElementGetText_t)(void* hObj);
typedef HRESULT (*XuiElementGetId_t)(void* hObj, LPCWSTR* ppszId);
typedef HRESULT (*XuiElementGetFirstChild_t)(void* hObj, void** phFirstChild);
typedef HRESULT (*XuiElementGetNext_t)(void* hObj, void** phNext);
typedef HRESULT (*XuiElementGetParent_t)(void* hObj, void** phParent);
typedef HRESULT (*XuiSendMessage_t)(void* hObj, XUIMessage_Min* pMessage);
typedef HRESULT (*XuiSceneCreate_t)(LPCWSTR szBasePath, LPCWSTR szScenePath, void* pvInitData, void** phScene);
typedef HRESULT (*XuiSceneNavigateFirst_t)(void* hParent, void* hFirst, BYTE userIndex);
typedef HRESULT (*XuiSceneNavigateForward_t)(void* hCur, BOOL bStayVisible, void* hFwd, BYTE userIndex);
typedef LONG    (*XamLoaderLaunchTitleEx_t)(LPCSTR szLaunchPath, LPCSTR szMountPath, LPCSTR szCmdLine, DWORD dwFlags);
typedef DWORD   (*XamShowMessageBoxUIEx_t)(HANDLE hOuter, LPCWSTR wszTitle, LPCWSTR wszText,
                                           DWORD cButtons, LPCWSTR* pwszButtons,
                                           DWORD dwFocusButton, void* resFun, DWORD dwFlags);
typedef DWORD   (*XamHudGetUserIndex_t)(void);

// Etiqueta visible en la pestana Multimedia de la Guia Xbox.
static const wchar_t* const kReplacedLabel = L"AnyLink 360";

// ---------------------------------------------------------------------------
// Estado de hooks IAT en hud.xex (9 ordinales, solo IAT, fail-closed).
// ---------------------------------------------------------------------------
enum HookIdx {
    H_SCENE_CREATE = 0,
    H_SCENE_NAV_FIRST,
    H_SCENE_NAV_FWD,
    H_XUI_SET_TEXT,
    H_XUI_SEND_MSG,
    H_XUI_BUBBLE,
    H_MSGBOX,
    H_MSGBOX_XUI,
    H_LAUNCH_TITLE_EX,
    H_COUNT
};

static const u32 kHookOrdinals[H_COUNT] = {
    855u, 857u, 858u, 867u, 863u, 802u, 714u, 745u, 421u
};

static IatHookRecord g_hooks[H_COUNT];
static u32            g_origAddr[H_COUNT];
static bool           g_hooksInstalled = false;
static bool           g_lastInstallFailedLogged = false;
static DWORD          g_lastInstallTryMs = 0u;

// Estado UI / control.
static XamShowMessageBoxUI_t g_pMsgBox = NULL;
static volatile LONG g_enabled = 0;
static volatile LONG g_inited = 0;
static volatile LONG g_shuttingDown = 0;
static volatile LONG g_openRequest = 0;
static volatile LONG g_workerRunning = 0;
static HANDLE        g_thread = NULL;
static DWORD         g_cooldownUntilMs = 0u;
static volatile LONG g_lastWmcInterceptMs = 0;
static volatile LONG g_lastOpenTriggerMs = 0;
static volatile LONG g_openStartMs = 0;
static volatile LONG g_panelOpened = 0;
static int           g_panelDevIndex = 0;
static volatile LONG g_guideLaunchAtMs = 0;
static volatile LONG g_guideHiddenAtMs = 0;
static volatile LONG g_guideReopenedAtMs = 0;
static volatile LONG g_guideSceneVisible = -1; // -1 desconocido, 0 oculta, 1 visible
static volatile LONG g_openRequireLaunch = 0;
static volatile LONG g_openUser = 0xFF;
static volatile LONG g_openViaId = 0;

enum GuideViaId {
    GUIDE_VIA_NONE = 0,
    GUIDE_VIA_745,
    GUIDE_VIA_714,
    GUIDE_VIA_421,
    GUIDE_VIA_863,
    GUIDE_VIA_802,
    GUIDE_VIA_OTHER
};

// Estado de renombrado XUI.
static volatile bool g_inTreeWalk = false;
static bool          g_loggedTextDetour = false;
static bool          g_loggedTreeRename = false;
static bool          g_loggedClickIntercept = false;
static void*         g_wmcElementObj = NULL;
static void*         g_wmcParentObj = NULL;
static void*         g_wmcGrandParentObj = NULL;
static void*         g_wmcListObj = NULL;
static int           g_wmcItemIndex = -1;
static int           g_wmcCurrentSel = -1;

// Estado del deslizador visual en vivo de volumen (Sonido / Microfono).
enum SliderMode {
    SLIDER_NONE  = 0,
    SLIDER_SOUND = 1,
    SLIDER_MIC   = 2
};
static volatile LONG g_sliderMode         = SLIDER_NONE;
static volatile LONG g_sliderBtVol        = 80;
static volatile LONG g_sliderUsbVol       = 80;
static volatile LONG g_sliderBtMuted      = 0;
static volatile LONG g_sliderUsbMuted     = 0;
static volatile LONG g_sliderMicVol       = 80;
static volatile LONG g_sliderMicMuted     = 0;
static volatile LONG g_sliderDirty        = 0;
static volatile LONG g_sliderLastKeyMs    = 0;
static void*         g_sliderBodyObj      = NULL;
static bool          g_sliderLoggedCap    = false;
static bool          g_sliderLoggedKey    = false;

static void FormatSliderBody(wchar_t* out, size_t cap) {
    if (!out || cap == 0u) return;
    const LONG mode = InterlockedCompareExchange(&g_sliderMode, 0, 0);
    if (mode == SLIDER_SOUND) {
        const unsigned int btVol = static_cast<unsigned int>(InterlockedCompareExchange(&g_sliderBtVol, 0, 0));
        const unsigned int usbVol = static_cast<unsigned int>(InterlockedCompareExchange(&g_sliderUsbVol, 0, 0));
        const bool btMuted = (InterlockedCompareExchange(&g_sliderBtMuted, 0, 0) != 0);
        const bool usbMuted = (InterlockedCompareExchange(&g_sliderUsbMuted, 0, 0) != 0);
        wchar_t btBar[32];
        wchar_t usbBar[32];
        GuideVolumeBarPolicy::FormatBar(btVol, btBar, 32u);
        GuideVolumeBarPolicy::FormatBar(usbVol, usbBar, 32u);
        _snwprintf(out, cap - 1u,
                   L"BT:  %s %u%% %s\nUSB: %s %u%% %s\n\n%s",
                   btBar, btVol, btMuted ? LT(LT_GP_MUTE) : LT(LT_GP_ON),
                   usbBar, usbVol, usbMuted ? LT(LT_GP_MUTE) : LT(LT_GP_ON),
                   LT(LT_GP_SLIDER_HINT));
        out[cap - 1u] = L'\0';
    } else if (mode == SLIDER_MIC) {
        const unsigned int micVol = static_cast<unsigned int>(InterlockedCompareExchange(&g_sliderMicVol, 0, 0));
        const bool micMuted = (InterlockedCompareExchange(&g_sliderMicMuted, 0, 0) != 0);
        wchar_t micBar[32];
        GuideVolumeBarPolicy::FormatBar(micVol, micBar, 32u);
        _snwprintf(out, cap - 1u,
                   L"%s: %u%% %s\n%s\n\n%s",
                   LT(LT_GP_MIC), micVol, micMuted ? LT(LT_GP_MUTE) : LT(LT_GP_ON),
                   micBar, LT(LT_GP_SLIDER_HINT));
        out[cap - 1u] = L'\0';
    } else {
        out[0] = L'\0';
    }
}

static bool IsSliderBarBodyText(LPCWSTR szText) {
    if (!szText || !IsMemoryAddressValid(szText)) return false;
    return wcschr(szText, L'[') != NULL && wcschr(szText, L']') != NULL && wcschr(szText, L'%') != NULL;
}

static bool HandleSliderKeyDown(XUIMessage_Min* pMessage) {
    if (!pMessage || pMessage->dwMessage != XUI_XM_KEYDOWN ||
        !pMessage->pvData || !IsMemoryAddressValid(pMessage->pvData)) {
        return false;
    }
    const LONG mode = InterlockedCompareExchange(&g_sliderMode, 0, 0);
    if (mode == SLIDER_NONE) return false;

    const XUIMessageInput_Min* pIn = reinterpret_cast<const XUIMessageInput_Min*>(pMessage->pvData);
    const int delta = GuideVolumeBarPolicy::KeyCodeToDelta(static_cast<uint32_t>(pIn->dwKeyCode));
    if (delta == 0) return false;

    const DWORD now = AnyLink_NowMs();
    const DWORD prev = static_cast<DWORD>(InterlockedCompareExchange(&g_sliderLastKeyMs, 0, 0));
    if (prev != 0u && (now - prev) < GUIDE_VOL_KEY_DEBOUNCE_MS) {
        pMessage->bHandled = TRUE;
        return true;
    }
    InterlockedExchange(&g_sliderLastKeyMs, static_cast<LONG>(now ? now : 1u));

    unsigned int newPrimary = 0u;
    if (mode == SLIDER_SOUND) {
        const unsigned int bt = GuideVolumeBarPolicy::ApplyDelta(
            static_cast<unsigned int>(InterlockedCompareExchange(&g_sliderBtVol, 0, 0)), delta);
        const unsigned int usb = GuideVolumeBarPolicy::ApplyDelta(
            static_cast<unsigned int>(InterlockedCompareExchange(&g_sliderUsbVol, 0, 0)), delta);
        InterlockedExchange(&g_sliderBtVol, static_cast<LONG>(bt));
        InterlockedExchange(&g_sliderUsbVol, static_cast<LONG>(usb));
        newPrimary = bt;
    } else if (mode == SLIDER_MIC) {
        const unsigned int mic = GuideVolumeBarPolicy::ApplyDelta(
            static_cast<unsigned int>(InterlockedCompareExchange(&g_sliderMicVol, 0, 0)), delta);
        InterlockedExchange(&g_sliderMicVol, static_cast<LONG>(mic));
        newPrimary = mic;
    }
    InterlockedExchange(&g_sliderDirty, 1);

    if (!g_sliderLoggedKey) {
        g_sliderLoggedKey = true;
        LogInfo("[GUIDE] Barra de volumen activa: key=0x%04X delta=%d vol=%u%% obj=%p.",
                static_cast<unsigned>(pIn->dwKeyCode), delta, newPrimary, g_sliderBodyObj);
    }

    if (g_sliderBodyObj != NULL &&
        g_origAddr[H_XUI_SET_TEXT] != 0u &&
        IsMemoryAddressValid(reinterpret_cast<void*>(g_origAddr[H_XUI_SET_TEXT]))) {
        wchar_t liveBody[384];
        FormatSliderBody(liveBody, sizeof(liveBody) / sizeof(liveBody[0]));
        XuiTextElementSetText_t origSetText =
            reinterpret_cast<XuiTextElementSetText_t>(g_origAddr[H_XUI_SET_TEXT]);
        origSetText(g_sliderBodyObj, liveBody);
    }

    pMessage->bHandled = TRUE;
    return true;
}

static void FlushPendingSliderVolume() {
    if (InterlockedExchange(&g_sliderDirty, 0) == 0) return;
    const LONG mode = InterlockedCompareExchange(&g_sliderMode, 0, 0);
    if (mode == SLIDER_SOUND) {
        const unsigned long bt = static_cast<unsigned long>(InterlockedCompareExchange(&g_sliderBtVol, 0, 0));
        const unsigned long usb = static_cast<unsigned long>(InterlockedCompareExchange(&g_sliderUsbVol, 0, 0));
        AnyLink360_SetVolume(bt);
        AnyLink360_SetUsbAudioVolume(usb);
    } else if (mode == SLIDER_MIC) {
        const unsigned long mic = static_cast<unsigned long>(InterlockedCompareExchange(&g_sliderMicVol, 0, 0));
        const unsigned long muted = (InterlockedCompareExchange(&g_sliderMicMuted, 0, 0) != 0) ? 1u : 0u;
        AnyLink360_SetMicControl(mic, muted);
    }
}

static bool ContainsCaseInsensitiveA(LPCSTR haystack, LPCSTR needle) {
    if (!haystack || !needle || !IsMemoryAddressValid(haystack)) return false;
    const size_t needleLen = strlen(needle);
    if (needleLen == 0u) return false;
    for (const char* p = haystack; *p != '\0'; ++p) {
        if (_strnicmp(p, needle, needleLen) == 0) return true;
    }
    return false;
}

static bool ContainsCaseInsensitiveW(LPCWSTR haystack, LPCWSTR needle) {
    if (!haystack || !needle || !IsMemoryAddressValid(haystack)) return false;
    const size_t needleLen = wcslen(needle);
    if (needleLen == 0u) return false;
    for (const wchar_t* p = haystack; *p != L'\0'; ++p) {
        if (_wcsnicmp(p, needle, needleLen) == 0) return true;
    }
    return false;
}

static bool IsWindowsMediaCenterText(LPCWSTR szText) {
    if (!szText || !IsMemoryAddressValid(szText)) return false;
    return ContainsCaseInsensitiveW(szText, L"Windows Media Center") ||
           ContainsCaseInsensitiveW(szText, L"Media Center");
}

static bool IsAnyLinkReplacedText(LPCWSTR szText) {
    if (!szText || !IsMemoryAddressValid(szText)) return false;
    return ContainsCaseInsensitiveW(szText, kReplacedLabel);
}

static bool IsWindowsMediaCenterPath(LPCSTR szPath) {
    if (!szPath || !IsMemoryAddressValid(szPath)) return false;
    return ContainsCaseInsensitiveA(szPath, "mcenter") ||
           ContainsCaseInsensitiveA(szPath, "ehshell") ||
           ContainsCaseInsensitiveA(szPath, "MediaCenter") ||
           ContainsCaseInsensitiveA(szPath, "FFFE07D1");
}

static void MarkWmcActivity() {
    InterlockedExchange(&g_lastWmcInterceptMs, static_cast<LONG>(AnyLink_NowMs()));
}

static bool HasRecentWmcActivity() {
    const DWORD last = static_cast<DWORD>(InterlockedCompareExchange(&g_lastWmcInterceptMs, 0, 0));
    if (last == 0u) return false;
    return (AnyLink_NowMs() - last) < 3000u;
}

static int GuideViaIdFromName(const char* via) {
    if (!via) return GUIDE_VIA_NONE;
    if (_stricmp(via, "745") == 0) return GUIDE_VIA_745;
    if (_stricmp(via, "714") == 0) return GUIDE_VIA_714;
    if (_stricmp(via, "421") == 0) return GUIDE_VIA_421;
    if (_stricmp(via, "863") == 0) return GUIDE_VIA_863;
    if (_stricmp(via, "802") == 0) return GUIDE_VIA_802;
    return GUIDE_VIA_OTHER;
}

static const char* GuideViaName(int id) {
    switch (id) {
        case GUIDE_VIA_745: return "745";
        case GUIDE_VIA_714: return "714";
        case GUIDE_VIA_421: return "421";
        case GUIDE_VIA_863: return "863";
        case GUIDE_VIA_802: return "802";
        case GUIDE_VIA_OTHER: return "other";
        default: return "none";
    }
}

static void ResetGuideOpenSignals() {
    InterlockedExchange(&g_guideLaunchAtMs, 0);
    InterlockedExchange(&g_guideHiddenAtMs, 0);
    InterlockedExchange(&g_guideReopenedAtMs, 0);
}

static bool IsWmcPrompt(LPCWSTR title, LPCWSTR text) {
    return IsWindowsMediaCenterText(title) || IsAnyLinkReplacedText(title) ||
           IsWindowsMediaCenterText(text) || IsAnyLinkReplacedText(text);
}

static void* SafeXuiGetParent(void* hObj) {
    if (!hObj || !IsMemoryAddressValid(hObj)) return NULL;
    XuiElementGetParent_t pfn = reinterpret_cast<XuiElementGetParent_t>(
        ResolveModuleExport("xam.xex", 817u));
    if (!pfn || !IsMemoryAddressValid(reinterpret_cast<void*>(pfn))) return NULL;
    void* parent = NULL;
    __try {
        if (SUCCEEDED(pfn(hObj, &parent)) && parent != NULL &&
            IsMemoryAddressValid(parent) && parent != hObj) {
            return parent;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return NULL;
}

// Guarda el hObj del texto renombrado y su cadena de ancestros (padre y
// abuelo) porque XN_PRESS/XM_PRESS puede llegar al boton/contenedor y no al
// elemento de texto que se renombro en el arbol XUI.
static void RememberWmcElement(void* hObj) {
    if (!hObj || !IsMemoryAddressValid(hObj)) return;
    g_wmcElementObj = hObj;
    void* parent = SafeXuiGetParent(hObj);
    void* grand  = parent ? SafeXuiGetParent(parent) : NULL;
    g_wmcParentObj = parent;
    g_wmcGrandParentObj = grand;
}

static bool MatchesRememberedWmc(void* hObj) {
    if (!hObj) return false;
    if (g_wmcElementObj != NULL && hObj == g_wmcElementObj) return true;
    if (g_wmcParentObj != NULL && hObj == g_wmcParentObj) return true;
    if (g_wmcGrandParentObj != NULL && hObj == g_wmcGrandParentObj) return true;
    return false;
}

static bool IsWmcSceneObject(void* hObj) {
    if (!hObj) return false;
    if (MatchesRememberedWmc(hObj) || hObj == g_wmcListObj) return true;
    void* cur = g_wmcListObj;
    for (int i = 0; i < 12 && cur != NULL; ++i) {
        cur = SafeXuiGetParent(cur);
        if (cur == hObj) return true;
    }
    cur = g_wmcElementObj;
    for (int i = 0; i < 12 && cur != NULL; ++i) {
        cur = SafeXuiGetParent(cur);
        if (cur == hObj) return true;
    }
    return false;
}

static void NotifyGuideSceneShowState(void* hObj, bool visible) {
    if (!IsWmcSceneObject(hObj)) return;
    InterlockedExchange(&g_guideSceneVisible, visible ? 1 : 0);
    const DWORD now = AnyLink_NowMs();
    if (!visible) {
        InterlockedExchange(&g_guideHiddenAtMs, static_cast<LONG>(now ? now : 1u));
        if (InterlockedCompareExchange(&g_openRequest, 0, 0) != 0) {
            const DWORD start = static_cast<DWORD>(
                InterlockedCompareExchange(&g_openStartMs, 0, 0));
            LogInfo("[GUIDE] Escena Guia oculta (hObj=0x%08X, ms_desde_clic=%u).",
                    reinterpret_cast<unsigned>(hObj),
                    static_cast<unsigned>(start ? (now - start) : 0u));
        }
        return;
    }
    if (InterlockedCompareExchange(&g_openRequest, 0, 0) != 0 &&
        InterlockedCompareExchange(&g_guideHiddenAtMs, 0, 0) != 0 &&
        InterlockedCompareExchange(&g_guideReopenedAtMs, 0, 0) == 0) {
        if (InterlockedCompareExchange(&g_openRequireLaunch, 0, 0) != 0 &&
            InterlockedCompareExchange(&g_guideLaunchAtMs, 0, 0) == 0) {
            return;
        }
        InterlockedExchange(&g_guideReopenedAtMs, static_cast<LONG>(now ? now : 1u));
        const DWORD start = static_cast<DWORD>(
            InterlockedCompareExchange(&g_openStartMs, 0, 0));
        LogInfo("[GUIDE] Guia reabierta durante la espera (showstate=true hObj=0x%08X, ms_desde_clic=%u).",
                reinterpret_cast<unsigned>(hObj),
                static_cast<unsigned>(start ? (now - start) : 0u));
    }
}

static void NotifyGuideNavigation(const char* source) {
    if (InterlockedCompareExchange(&g_openRequest, 0, 0) == 0) return;
    if (InterlockedCompareExchange(&g_guideHiddenAtMs, 0, 0) == 0) return;
    if (InterlockedCompareExchange(&g_guideReopenedAtMs, 0, 0) != 0) return;
    if (InterlockedCompareExchange(&g_openRequireLaunch, 0, 0) != 0 &&
        InterlockedCompareExchange(&g_guideLaunchAtMs, 0, 0) == 0) {
        return;
    }
    const DWORD now = AnyLink_NowMs();
    InterlockedExchange(&g_guideReopenedAtMs, static_cast<LONG>(now ? now : 1u));
    const DWORD start = static_cast<DWORD>(
        InterlockedCompareExchange(&g_openStartMs, 0, 0));
    LogInfo("[GUIDE] Guia reabierta durante la espera (%s, ms_desde_clic=%u).",
            source ? source : "nav",
            static_cast<unsigned>(start ? (now - start) : 0u));
}

static void NotifyGuideLaunchAttempt() {
    const DWORD now = AnyLink_NowMs();
    if (InterlockedCompareExchange(&g_openRequest, 0, 0) != 0) {
        // La ocultacion previa al lanzamiento suele ser el aviso de WMC; solo
        // cuenta la que ocurra despues de interceptar el lanzamiento.
        InterlockedExchange(&g_guideHiddenAtMs, 0);
    }
    InterlockedExchange(&g_guideLaunchAtMs, static_cast<LONG>(now ? now : 1u));
    const DWORD start = static_cast<DWORD>(
        InterlockedCompareExchange(&g_openStartMs, 0, 0));
    LogInfo("[GUIDE] Lanzamiento WMC interceptado via 421 (launch=1, ms_desde_clic=%u).",
            static_cast<unsigned>(start ? (now - start) : 0u));
}

static DWORD ResolveGuideUserIndex() {
    XamHudGetUserIndex_t pfnHudUser = reinterpret_cast<XamHudGetUserIndex_t>(
        ResolveModuleExport("xam.xex", 969u));
    if (pfnHudUser && IsMemoryAddressValid(reinterpret_cast<void*>(pfnHudUser))) {
        __try {
            const DWORD hudUser = pfnHudUser();
            if (hudUser < 4u) return hudUser;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    const u8 xvUser = Xv_GetUserIndex();
    if (xvUser < 4u) return static_cast<DWORD>(xvUser);
    return 0u;
}

static void WideToSafeAscii(LPCWSTR src, char* dst, size_t cap) {
    if (!dst || cap == 0u) return;
    size_t n = 0u;
    if (src && IsMemoryAddressValid(src)) {
        __try {
            while (src[n] != L'\0' && n + 1u < cap) {
                const wchar_t c = src[n];
                dst[n] = (c >= 32 && c < 127) ? static_cast<char>(c) : '?';
                ++n;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    dst[n] = '\0';
}

static bool RequestOpenMenuVia(const char* via) {
    if (InterlockedCompareExchange(&g_enabled, 0, 0) == 0 ||
        InterlockedCompareExchange(&g_shuttingDown, 0, 0) != 0 ||
        InterlockedCompareExchange(&g_inAnyLinkUi, 0, 0) != 0) {
        return false;
    }
    const DWORD now = AnyLink_NowMs();
    const DWORD last = static_cast<DWORD>(InterlockedCompareExchange(&g_lastOpenTriggerMs, 0, 0));
    const bool debounced = (last != 0u && (now - last) < 500u);
    const bool pending = (InterlockedCompareExchange(&g_openRequest, 0, 0) != 0);
    const DWORD pendingStart = static_cast<DWORD>(
        InterlockedCompareExchange(&g_openStartMs, 0, 0));
    const DWORD user = ResolveGuideUserIndex();
    const int viaId = GuideViaIdFromName(via);

    MarkWmcActivity();
    LogInfo("[GUIDE] Clic AnyLink interceptado via %s (user=%u, pendiente=%d, debounce=%d, "
            "ms_desde_ultimo_clic=%u, ms_desde_primer_clic=%u, scene=%ld).",
            via ? via : "802", static_cast<unsigned>(user), pending ? 1 : 0,
            debounced ? 1 : 0, static_cast<unsigned>(last ? (now - last) : 0u),
            static_cast<unsigned>(pendingStart ? (now - pendingStart) : 0u),
            static_cast<long>(InterlockedCompareExchange(&g_guideSceneVisible, 0, 0)));

    if (debounced) {
        return false;
    }
    InterlockedExchange(&g_lastOpenTriggerMs, static_cast<LONG>(now ? now : 1u));
    if (!pending) {
        ResetGuideOpenSignals();
        InterlockedExchange(&g_openViaId, static_cast<LONG>(viaId));
        // 745/714 cancelan limpiamente el aviso WMC (0x800704C7) y abren el
        // panel directo tras asentamiento corto sin esperar 421.
        InterlockedExchange(&g_openRequireLaunch, 0);
        InterlockedExchange(&g_openUser, static_cast<LONG>(user));
        InterlockedExchange(&g_openStartMs, static_cast<LONG>(now ? now : 1u));
        InterlockedExchange(&g_openRequest, 1);
        LogInfo("[GUIDE] Apertura planificada via %s (user=%u, scene=%ld, modo=%s).",
                GuideViaName(viaId), static_cast<unsigned>(user),
                static_cast<long>(InterlockedCompareExchange(&g_guideSceneVisible, 0, 0)),
                (viaId == GUIDE_VIA_421) ? "esperar_cierre" : "directo_150ms");
    }
    return true;
}

static void RequestOpenMenu() {
    (void)RequestOpenMenuVia("802");
}

static void LogTextDetourOnce(const char* sourceFn, void* hObj, int itemIdx) {
    if (!g_loggedTextDetour) {
        g_loggedTextDetour = true;
        LogInfo("[GUIDE] Texto renombrado (%s): Windows Media Center -> AnyLink 360 (hObj=0x%08X, item=%d).",
                sourceFn, reinterpret_cast<unsigned>(hObj), itemIdx);
    }
}

static void LogClickInterceptOnce(const char* sourceFn) {
    if (!g_loggedClickIntercept) {
        g_loggedClickIntercept = true;
        LogInfo("[GUIDE] Acceso AnyLink interceptado (%s); abriendo panel rapido.", sourceFn);
    }
}

static LPCWSTR SafeXuiControlGetText(void* hObj) {
    if (!hObj || g_origAddr[H_XUI_SEND_MSG] == 0u ||
        !IsMemoryAddressValid(reinterpret_cast<void*>(g_origAddr[H_XUI_SEND_MSG]))) {
        return NULL;
    }
    XUIMessageSourceText_Min msgExt;
    memset(&msgExt, 0, sizeof(msgExt));
    XUIMessage_Min msg;
    memset(&msg, 0, sizeof(msg));
    msg.cbSize = sizeof(msg);
    msg.dwMessage = XUI_XM_GET_SOURCE_TEXT;
    msg.cbData = sizeof(msgExt);
    msg.pvData = &msgExt;
    XuiSendMessage_t origFn = reinterpret_cast<XuiSendMessage_t>(g_origAddr[H_XUI_SEND_MSG]);
    if (SUCCEEDED(origFn(hObj, &msg)) && msgExt.szText && IsMemoryAddressValid(msgExt.szText)) {
        return msgExt.szText;
    }
    return NULL;
}

static void SafeXuiControlSetText(void* hObj, LPCWSTR szText) {
    if (!hObj || !szText || g_origAddr[H_XUI_SEND_MSG] == 0u ||
        !IsMemoryAddressValid(reinterpret_cast<void*>(g_origAddr[H_XUI_SEND_MSG]))) {
        return;
    }
    XUIMessageSourceText_Min msgExt;
    memset(&msgExt, 0, sizeof(msgExt));
    msgExt.szText = szText;
    msgExt.bDisplay = TRUE;
    XUIMessage_Min msg;
    memset(&msg, 0, sizeof(msg));
    msg.cbSize = sizeof(msg);
    msg.dwMessage = XUI_XM_SET_SOURCE_TEXT;
    msg.cbData = sizeof(msgExt);
    msg.pvData = &msgExt;
    XuiSendMessage_t origFn = reinterpret_cast<XuiSendMessage_t>(g_origAddr[H_XUI_SEND_MSG]);
    origFn(hObj, &msg);
}

static void RenameWmcInSubtree(
    void* hNode, int depth, int& visitedCount,
    XuiElementGetFirstChild_t pfnFirstChild,
    XuiElementGetNext_t pfnNext,
    XuiTextElementGetText_t pfnGetText) {
    if (!hNode || depth > 8 || visitedCount >= 128) return;
    ++visitedCount;
    LPCWSTR ctrlText = SafeXuiControlGetText(hNode);
    LPCWSTR elemText = pfnGetText ? pfnGetText(hNode) : NULL;
    const bool matchedCtrl = IsWindowsMediaCenterText(ctrlText);
    const bool matchedElem = IsWindowsMediaCenterText(elemText);
    if (matchedCtrl || matchedElem) {
        RememberWmcElement(hNode);
        if (matchedCtrl) SafeXuiControlSetText(hNode, kReplacedLabel);
        if (matchedElem && g_origAddr[H_XUI_SET_TEXT] != 0u &&
            IsMemoryAddressValid(reinterpret_cast<void*>(g_origAddr[H_XUI_SET_TEXT]))) {
            XuiTextElementSetText_t origSetText =
                reinterpret_cast<XuiTextElementSetText_t>(g_origAddr[H_XUI_SET_TEXT]);
            origSetText(hNode, kReplacedLabel);
        }
        if (!g_loggedTreeRename) {
            g_loggedTreeRename = true;
            LogInfo("[GUIDE] Boton Windows Media Center renombrado en arbol XUI (hObj=0x%08X, depth=%d).",
                    reinterpret_cast<unsigned>(hNode), depth);
        }
    }
    if (pfnFirstChild && pfnNext) {
        void* child = NULL;
        if (SUCCEEDED(pfnFirstChild(hNode, &child)) && child != NULL) {
            int siblingGuard = 0;
            while (child != NULL && visitedCount < 128 && siblingGuard < 64) {
                RenameWmcInSubtree(child, depth + 1, visitedCount, pfnFirstChild, pfnNext, pfnGetText);
                void* nextChild = NULL;
                if (FAILED(pfnNext(child, &nextChild))) break;
                child = nextChild;
                ++siblingGuard;
            }
        }
    }
}

static void WalkSceneForWmc(void* hScene) {
    if (!hScene || g_inTreeWalk) return;
    g_inTreeWalk = true;
    __try {
        XuiElementGetFirstChild_t pfnFirstChild = reinterpret_cast<XuiElementGetFirstChild_t>(
            ResolveModuleExport("xam.xex", 811));
        XuiElementGetNext_t pfnNext = reinterpret_cast<XuiElementGetNext_t>(
            ResolveModuleExport("xam.xex", 816));
        XuiTextElementGetText_t pfnGetText = reinterpret_cast<XuiTextElementGetText_t>(
            ResolveModuleExport("xam.xex", 870));
        int visited = 0;
        RenameWmcInSubtree(hScene, 0, visited, pfnFirstChild, pfnNext, pfnGetText);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LogError("[GUIDE] Excepcion controlada en WalkSceneForWmc: 0x%08X",
                 static_cast<unsigned>(GetExceptionCode()));
    }
    g_inTreeWalk = false;
}

static int GetListSelectedItem(void* hListObj) {
    if (g_origAddr[H_XUI_SEND_MSG] != 0u &&
        IsMemoryAddressValid(reinterpret_cast<void*>(g_origAddr[H_XUI_SEND_MSG]))) {
        XUIMessageGetCurSel_Min selData;
        memset(&selData, 0, sizeof(selData));
        selData.iItem = -1;
        XUIMessage_Min msg;
        memset(&msg, 0, sizeof(msg));
        msg.cbSize = sizeof(msg);
        msg.dwMessage = XUI_XM_GET_CURSEL;
        msg.cbData = sizeof(selData);
        msg.pvData = &selData;
        XuiSendMessage_t origFn = reinterpret_cast<XuiSendMessage_t>(g_origAddr[H_XUI_SEND_MSG]);
        if (SUCCEEDED(origFn(hListObj, &msg))) return selData.iItem;
    }
    return g_wmcCurrentSel;
}

static bool IsTargetWmcElement(void* hObj) {
    if (!hObj) return false;
    // Coincidencia directa con el hObj renombrado, su padre o abuelo (un
    // XN_PRESS/XM_PRESS suele llegar al boton/contenedor, no al texto hijo).
    if (MatchesRememberedWmc(hObj)) return true;
    // Tambien si el objetivo es un hijo de alguno de los elementos guardados.
    void* ancestor = hObj;
    for (int depth = 0; depth < 3 && ancestor != NULL; ++depth) {
        ancestor = SafeXuiGetParent(ancestor);
        if (ancestor == NULL) break;
        if (MatchesRememberedWmc(ancestor)) return true;
    }
    XuiTextElementGetText_t pfnGetText = reinterpret_cast<XuiTextElementGetText_t>(
        ResolveModuleExport("xam.xex", 870));
    if (pfnGetText) {
        LPCWSTR txt = pfnGetText(hObj);
        if (IsWindowsMediaCenterText(txt) || IsAnyLinkReplacedText(txt)) {
            RememberWmcElement(hObj);
            return true;
        }
    }
    XuiElementGetId_t pfnGetId = reinterpret_cast<XuiElementGetId_t>(
        ResolveModuleExport("xam.xex", 814));
    if (pfnGetId) {
        LPCWSTR elemId = NULL;
        if (pfnGetId(hObj, &elemId) == 0 && elemId != NULL && IsMemoryAddressValid(elemId)) {
            if (ContainsCaseInsensitiveW(elemId, L"MediaCenter") ||
                ContainsCaseInsensitiveW(elemId, L"WMC")) {
                RememberWmcElement(hObj);
                return true;
            }
        }
    }
    return false;
}

static bool IsPressedWmcControl(void* hTarget) {
    if (!hTarget) return false;
    if (g_wmcListObj != NULL && hTarget == g_wmcListObj && g_wmcItemIndex >= 0) {
        if (GetListSelectedItem(hTarget) == g_wmcItemIndex) return true;
    }
    return IsTargetWmcElement(hTarget);
}

// ---------------------------------------------------------------------------
// Detours. Todos pasan de largo si el panel esta deshabilitado.
// ---------------------------------------------------------------------------
static DWORD Hook_XamShowMessageBoxUI(
    DWORD dwUserIndex, LPCWSTR wszTitle, LPCWSTR wszText, DWORD cButtons,
    LPCWSTR* pwszButtons, DWORD dwFocusButton, DWORD dwFlags,
    MESSAGEBOX_RESULT* pResult, XOVERLAPPED* pOverlapped) {
    __try {
        const bool enabled = (InterlockedCompareExchange(&g_enabled, 0, 0) != 0);
        const bool inOwnUi = (InterlockedCompareExchange(&g_inAnyLinkUi, 0, 0) != 0);
        if (GuidePanelOpenPolicy::ShouldInterceptMessageBox(
                enabled, inOwnUi, IsWmcPrompt(wszTitle, wszText))) {
            MarkWmcActivity();
            if (pResult && IsMemoryAddressValid(pResult)) {
                pResult->dwButtonPressed = 1u;
            }
            RequestOpenMenuVia("714");
            if (pOverlapped && IsMemoryAddressValid(pOverlapped)) {
                pOverlapped->InternalLow = ERROR_CANCELLED;
                pOverlapped->InternalHigh = 0;
                return ERROR_IO_PENDING;
            }
            return ERROR_CANCELLED;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LogError("[GUIDE] Excepcion en Hook_XamShowMessageBoxUI: 0x%08X",
                 static_cast<unsigned>(GetExceptionCode()));
    }
    if (g_origAddr[H_MSGBOX] != 0u && IsMemoryAddressValid(reinterpret_cast<void*>(g_origAddr[H_MSGBOX]))) {
        XamShowMessageBoxUI_t origFn = reinterpret_cast<XamShowMessageBoxUI_t>(g_origAddr[H_MSGBOX]);
        return origFn(dwUserIndex, wszTitle, wszText, cButtons, pwszButtons,
                      dwFocusButton, dwFlags, pResult, pOverlapped);
    }
    return ERROR_CANCELLED;
}

// xam.xex@745 XamShowMessageBox: variante XUI usada por hud.xex tanto para el
// aviso de salida de Windows Media Center como para renderizar los dialogos
// FE/2100D enviados por XamShowMessageBoxUI@714.
// CRITICO:
// 1) Si g_inAnyLinkUi != 0, es NUESTRO propio dialogo AnyLink 360: DEBE pasar
//    directo a origFn sin interceptarse (interceptarlo dejaba el panel en
//    blanco y el overlapped de 714 colgado 60 s).
// 2) Al interceptar el aviso de WMC (g_inAnyLinkUi == 0), devolver
//    0x800704C7 (ERROR_CANCELLED), NUNCA ERROR_SUCCESS: devolver 0 sin invocar
//    resFun deja a hud.xex esperando un callback que nunca llega y no dispara 421.
static DWORD Hook_XamShowMessageBox(
    HANDLE hOuter, LPCWSTR wszTitle, LPCWSTR wszText, DWORD cButtons,
    LPCWSTR* pwszButtons, DWORD dwFocusButton, void* resFun, DWORD dwFlags) {
    __try {
        const bool enabled = (InterlockedCompareExchange(&g_enabled, 0, 0) != 0);
        const bool inOwnUi = (InterlockedCompareExchange(&g_inAnyLinkUi, 0, 0) != 0);
        if (enabled && inOwnUi) {
            char titleAsc[48];
            WideToSafeAscii(wszTitle, titleAsc, sizeof(titleAsc));
            LogInfo("[GUIDE] Ruta 745: paso directo al dialogo propio de AnyLink (title='%s', botones=%u).",
                    titleAsc, static_cast<unsigned>(cButtons));
        } else if (GuidePanelOpenPolicy::ShouldInterceptMessageBox(
                       enabled, inOwnUi, IsWmcPrompt(wszTitle, wszText))) {
            char titleAsc[48];
            WideToSafeAscii(wszTitle, titleAsc, sizeof(titleAsc));
            MarkWmcActivity();
            RequestOpenMenuVia("745");
            LogInfo("[GUIDE] Ruta 745: aviso WMC cancelado (0x800704C7, title='%s', botones=%u); abriendo panel AnyLink.",
                    titleAsc, static_cast<unsigned>(cButtons));
            return static_cast<DWORD>(0x800704C7u); // HRESULT_FROM_WIN32(ERROR_CANCELLED)
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LogError("[GUIDE] Excepcion en Hook_XamShowMessageBox: 0x%08X",
                 static_cast<unsigned>(GetExceptionCode()));
    }
    if (g_origAddr[H_MSGBOX_XUI] != 0u &&
        IsMemoryAddressValid(reinterpret_cast<void*>(g_origAddr[H_MSGBOX_XUI]))) {
        XamShowMessageBoxUIEx_t origFn =
            reinterpret_cast<XamShowMessageBoxUIEx_t>(g_origAddr[H_MSGBOX_XUI]);
        return origFn(hOuter, wszTitle, wszText, cButtons, pwszButtons,
                      dwFocusButton, resFun, dwFlags);
    }
    return static_cast<DWORD>(0x800704C7u);
}

static HRESULT Hook_XuiSceneCreate(LPCWSTR szBasePath, LPCWSTR szScenePath, void* pvInitData, void** phScene) {
    HRESULT hr = E_FAIL;
    if (g_origAddr[H_SCENE_CREATE] != 0u &&
        IsMemoryAddressValid(reinterpret_cast<void*>(g_origAddr[H_SCENE_CREATE]))) {
        XuiSceneCreate_t origFn = reinterpret_cast<XuiSceneCreate_t>(g_origAddr[H_SCENE_CREATE]);
        hr = origFn(szBasePath, szScenePath, pvInitData, phScene);
    }
    if (InterlockedCompareExchange(&g_enabled, 0, 0) != 0 &&
        SUCCEEDED(hr) && phScene && IsMemoryAddressValid(phScene) && *phScene != NULL) {
        WalkSceneForWmc(*phScene);
    }
    return hr;
}

static HRESULT Hook_XuiSceneNavigateFirst(void* hParent, void* hFirst, BYTE userIndex) {
    HRESULT hr = E_FAIL;
    if (g_origAddr[H_SCENE_NAV_FIRST] != 0u &&
        IsMemoryAddressValid(reinterpret_cast<void*>(g_origAddr[H_SCENE_NAV_FIRST]))) {
        XuiSceneNavigateFirst_t origFn = reinterpret_cast<XuiSceneNavigateFirst_t>(g_origAddr[H_SCENE_NAV_FIRST]);
        hr = origFn(hParent, hFirst, userIndex);
    }
    if (InterlockedCompareExchange(&g_enabled, 0, 0) != 0 && SUCCEEDED(hr) && hFirst != NULL) {
        WalkSceneForWmc(hFirst);
    }
    return hr;
}

static HRESULT Hook_XuiSceneNavigateForward(void* hCur, BOOL bStayVisible, void* hFwd, BYTE userIndex) {
    HRESULT hr = E_FAIL;
    if (g_origAddr[H_SCENE_NAV_FWD] != 0u &&
        IsMemoryAddressValid(reinterpret_cast<void*>(g_origAddr[H_SCENE_NAV_FWD]))) {
        XuiSceneNavigateForward_t origFn = reinterpret_cast<XuiSceneNavigateForward_t>(g_origAddr[H_SCENE_NAV_FWD]);
        hr = origFn(hCur, bStayVisible, hFwd, userIndex);
    }
    if (InterlockedCompareExchange(&g_enabled, 0, 0) != 0 && SUCCEEDED(hr) && hFwd != NULL) {
        WalkSceneForWmc(hFwd);
    }
    return hr;
}

static HRESULT Hook_XuiTextElementSetText(void* hObj, LPCWSTR szText) {
    LPCWSTR effectiveText = szText;
    if (InterlockedCompareExchange(&g_enabled, 0, 0) != 0) {
        __try {
            if (InterlockedCompareExchange(&g_inAnyLinkUi, 0, 0) != 0 &&
                InterlockedCompareExchange(&g_sliderMode, 0, 0) != SLIDER_NONE &&
                hObj != NULL && IsSliderBarBodyText(szText)) {
                g_sliderBodyObj = hObj;
                if (!g_sliderLoggedCap) {
                    g_sliderLoggedCap = true;
                    LogInfo("[GUIDE] Texto de barra de volumen capturado (obj=%p).", hObj);
                }
            } else if (IsWindowsMediaCenterText(szText)) {
                RememberWmcElement(hObj);
                effectiveText = kReplacedLabel;
                LogTextDetourOnce("XuiTextElementSetText@867", hObj, -1);
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            effectiveText = szText;
        }
    }
    if (g_origAddr[H_XUI_SET_TEXT] != 0u &&
        IsMemoryAddressValid(reinterpret_cast<void*>(g_origAddr[H_XUI_SET_TEXT]))) {
        XuiTextElementSetText_t origFn = reinterpret_cast<XuiTextElementSetText_t>(g_origAddr[H_XUI_SET_TEXT]);
        return origFn(hObj, effectiveText);
    }
    return E_FAIL;
}

static HRESULT Hook_XuiSendMessage(void* hObj, XUIMessage_Min* pMessage) {
    bool isGetSourceText = false;
    bool shouldWalkOnShow = false;
    const bool enabled = (InterlockedCompareExchange(&g_enabled, 0, 0) != 0);
    const bool inOwnUi = (InterlockedCompareExchange(&g_inAnyLinkUi, 0, 0) != 0);
    if (enabled && inOwnUi && InterlockedCompareExchange(&g_sliderMode, 0, 0) != SLIDER_NONE) {
        __try {
            if (pMessage && IsMemoryAddressValid(pMessage)) {
                if (pMessage->dwMessage == XUI_XM_KEYDOWN && HandleSliderKeyDown(pMessage)) {
                    return S_OK;
                }
                if (pMessage->dwMessage == XUI_XM_SET_SOURCE_TEXT &&
                    pMessage->pvData && IsMemoryAddressValid(pMessage->pvData)) {
                    XUIMessageSourceText_Min* pSrc = reinterpret_cast<XUIMessageSourceText_Min*>(pMessage->pvData);
                    if (hObj != NULL && IsSliderBarBodyText(pSrc->szText)) {
                        g_sliderBodyObj = hObj;
                    }
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    if (enabled && !inOwnUi) {
        __try {
            if (pMessage && IsMemoryAddressValid(pMessage)) {
                if (pMessage->dwMessage == XUI_XM_SET_SOURCE_TEXT &&
                    pMessage->pvData && IsMemoryAddressValid(pMessage->pvData)) {
                    XUIMessageSourceText_Min* pSrc = reinterpret_cast<XUIMessageSourceText_Min*>(pMessage->pvData);
                    if (IsWindowsMediaCenterText(pSrc->szText)) {
                        if (g_wmcElementObj == NULL || g_wmcElementObj == hObj)
                            RememberWmcElement(hObj);
                        g_wmcListObj = hObj;
                        g_wmcItemIndex = pSrc->iItem;
                        pSrc->szText = kReplacedLabel;
                        pSrc->bDisplay = TRUE;
                        LogTextDetourOnce("XuiSendMessage/XM_SET_SOURCE_TEXT", hObj, pSrc->iItem);
                    }
                } else if (pMessage->dwMessage == XUI_XM_GET_SOURCE_TEXT) {
                    isGetSourceText = true;
                } else if (pMessage->dwMessage == XUI_XM_SET_SHOWSTATE &&
                           pMessage->pvData && IsMemoryAddressValid(pMessage->pvData)) {
                    XUIMessageShowstate_Min* pShow = reinterpret_cast<XUIMessageShowstate_Min*>(pMessage->pvData);
                    NotifyGuideSceneShowState(hObj, pShow->bShow != FALSE);
                    if (pShow->bShow) shouldWalkOnShow = true;
                } else if (pMessage->dwMessage == XUI_XM_ENTER_TAB) {
                    NotifyGuideNavigation("XM_ENTER_TAB");
                    shouldWalkOnShow = true;
                } else if (pMessage->dwMessage == XUI_XM_PRESS) {
                    if (IsPressedWmcControl(hObj)) {
                        pMessage->bHandled = TRUE;
                        RequestOpenMenuVia("863");
                        return S_OK;
                    } else {
                        NotifyGuideNavigation("XUI_XM_PRESS");
                    }
                } else if (pMessage->dwMessage == XUI_XM_NOTIFY &&
                           pMessage->pvData && IsMemoryAddressValid(pMessage->pvData)) {
                    XUINotify_Min* pNotify = reinterpret_cast<XUINotify_Min*>(pMessage->pvData);
                    if (pNotify->dwNotify == XUI_XN_SELCHANGED &&
                        pNotify->hObjSource == g_wmcListObj &&
                        pNotify->pvData && IsMemoryAddressValid(pNotify->pvData)) {
                        XUINotifySelChanged_Min* pSel = reinterpret_cast<XUINotifySelChanged_Min*>(pNotify->pvData);
                        g_wmcCurrentSel = pSel->iItem;
                    } else if (pNotify->dwNotify == XUI_XN_PRESS && IsPressedWmcControl(pNotify->hObjSource)) {
                        pMessage->bHandled = TRUE;
                        RequestOpenMenuVia("863");
                        return S_OK;
                    } else if (pNotify->dwNotify == XUI_XN_PRESS) {
                        NotifyGuideNavigation("XUI_XN_PRESS");
                    }
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            LogError("[GUIDE] Excepcion en Hook_XuiSendMessage (pre): 0x%08X",
                     static_cast<unsigned>(GetExceptionCode()));
        }
    }

    HRESULT hr = E_FAIL;
    if (g_origAddr[H_XUI_SEND_MSG] != 0u &&
        IsMemoryAddressValid(reinterpret_cast<void*>(g_origAddr[H_XUI_SEND_MSG]))) {
        XuiSendMessage_t origFn = reinterpret_cast<XuiSendMessage_t>(g_origAddr[H_XUI_SEND_MSG]);
        hr = origFn(hObj, pMessage);
    }

    if (enabled && !inOwnUi) {
        if (isGetSourceText && SUCCEEDED(hr)) {
            __try {
                if (pMessage->pvData && IsMemoryAddressValid(pMessage->pvData)) {
                    XUIMessageSourceText_Min* pSrc = reinterpret_cast<XUIMessageSourceText_Min*>(pMessage->pvData);
                    if (IsWindowsMediaCenterText(pSrc->szText)) {
                        if (g_wmcElementObj == NULL || g_wmcElementObj == hObj)
                            RememberWmcElement(hObj);
                        g_wmcListObj = hObj;
                        g_wmcItemIndex = pSrc->iItem;
                        pSrc->szText = kReplacedLabel;
                        pSrc->bDisplay = TRUE;
                        LogTextDetourOnce("XuiSendMessage/XM_GET_SOURCE_TEXT", hObj, pSrc->iItem);
                    }
                }
            } __except (EXCEPTION_EXECUTE_HANDLER) {
            }
        } else if (shouldWalkOnShow && SUCCEEDED(hr) && hObj != NULL) {
            WalkSceneForWmc(hObj);
        }
    }
    return hr;
}

static HRESULT Hook_XuiBubbleMessage(void* hObj, XUIMessage_Min* pMessage) {
    if (InterlockedCompareExchange(&g_enabled, 0, 0) != 0 &&
        InterlockedCompareExchange(&g_inAnyLinkUi, 0, 0) != 0 &&
        InterlockedCompareExchange(&g_sliderMode, 0, 0) != SLIDER_NONE) {
        __try {
            if (pMessage && IsMemoryAddressValid(pMessage) &&
                pMessage->dwMessage == XUI_XM_KEYDOWN && HandleSliderKeyDown(pMessage)) {
                return S_OK;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    if (InterlockedCompareExchange(&g_enabled, 0, 0) != 0 &&
        InterlockedCompareExchange(&g_inAnyLinkUi, 0, 0) == 0) {
        __try {
            if (pMessage && IsMemoryAddressValid(pMessage)) {
                if (pMessage->dwMessage == XUI_XM_NOTIFY &&
                    pMessage->pvData && IsMemoryAddressValid(pMessage->pvData)) {
                    XUINotify_Min* pNotify = reinterpret_cast<XUINotify_Min*>(pMessage->pvData);
                    if (pNotify->dwNotify == XUI_XN_PRESS && IsPressedWmcControl(pNotify->hObjSource)) {
                        pMessage->bHandled = TRUE;
                        RequestOpenMenuVia("802");
                        return S_OK;
                    } else if (pNotify->dwNotify == XUI_XN_PRESS) {
                        NotifyGuideNavigation("XUI_XN_PRESS(802)");
                    }
                } else if (pMessage->dwMessage == XUI_XM_PRESS && IsPressedWmcControl(hObj)) {
                    pMessage->bHandled = TRUE;
                    RequestOpenMenuVia("802");
                    return S_OK;
                } else if (pMessage->dwMessage == XUI_XM_PRESS) {
                    NotifyGuideNavigation("XUI_XM_PRESS(802)");
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            LogError("[GUIDE] Excepcion en Hook_XuiBubbleMessage: 0x%08X",
                     static_cast<unsigned>(GetExceptionCode()));
        }
    }
    if (g_origAddr[H_XUI_BUBBLE] != 0u &&
        IsMemoryAddressValid(reinterpret_cast<void*>(g_origAddr[H_XUI_BUBBLE]))) {
        XuiSendMessage_t origFn = reinterpret_cast<XuiSendMessage_t>(g_origAddr[H_XUI_BUBBLE]);
        return origFn(hObj, pMessage);
    }
    return E_FAIL;
}

static LONG Hook_XamLoaderLaunchTitleEx(LPCSTR szLaunchPath, LPCSTR szMountPath, LPCSTR szCmdLine, DWORD dwFlags) {
    __try {
        const bool isWmc = IsWindowsMediaCenterPath(szLaunchPath) || IsWindowsMediaCenterPath(szCmdLine);
        const bool hasExplicitOtherTitle = (szLaunchPath != NULL && IsMemoryAddressValid(szLaunchPath) &&
                                            szLaunchPath[0] != '\0' && !isWmc);
        if (InterlockedCompareExchange(&g_enabled, 0, 0) != 0 &&
            (isWmc || (!hasExplicitOtherTitle &&
                       (HasRecentWmcActivity() ||
                        InterlockedCompareExchange(&g_inAnyLinkUi, 0, 0) != 0)))) {
            MarkWmcActivity();
            RequestOpenMenuVia("421");
            NotifyGuideLaunchAttempt();
            return 0;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LogError("[GUIDE] Excepcion en Hook_XamLoaderLaunchTitleEx: 0x%08X",
                 static_cast<unsigned>(GetExceptionCode()));
    }
    if (g_origAddr[H_LAUNCH_TITLE_EX] != 0u &&
        IsMemoryAddressValid(reinterpret_cast<void*>(g_origAddr[H_LAUNCH_TITLE_EX]))) {
        XamLoaderLaunchTitleEx_t origFn =
            reinterpret_cast<XamLoaderLaunchTitleEx_t>(g_origAddr[H_LAUNCH_TITLE_EX]);
        return origFn(szLaunchPath, szMountPath, szCmdLine, dwFlags);
    }
    return 0;
}

static void* DetourForIndex(int idx) {
    switch (idx) {
        case H_SCENE_CREATE:    return reinterpret_cast<void*>(Hook_XuiSceneCreate);
        case H_SCENE_NAV_FIRST: return reinterpret_cast<void*>(Hook_XuiSceneNavigateFirst);
        case H_SCENE_NAV_FWD:   return reinterpret_cast<void*>(Hook_XuiSceneNavigateForward);
        case H_XUI_SET_TEXT:    return reinterpret_cast<void*>(Hook_XuiTextElementSetText);
        case H_XUI_SEND_MSG:    return reinterpret_cast<void*>(Hook_XuiSendMessage);
        case H_XUI_BUBBLE:      return reinterpret_cast<void*>(Hook_XuiBubbleMessage);
        case H_MSGBOX:          return reinterpret_cast<void*>(Hook_XamShowMessageBoxUI);
        case H_MSGBOX_XUI:      return reinterpret_cast<void*>(Hook_XamShowMessageBox);
        case H_LAUNCH_TITLE_EX: return reinterpret_cast<void*>(Hook_XamLoaderLaunchTitleEx);
        default: return NULL;
    }
}

static void TryInstallHooks() {
    if (InterlockedCompareExchange(&g_inited, 0, 0) == 0 ||
        InterlockedCompareExchange(&g_enabled, 0, 0) == 0) {
        return;
    }
    const DWORD now = AnyLink_NowMs();
    if (g_lastInstallTryMs != 0u && (now - g_lastInstallTryMs) < 2000u) return;
    g_lastInstallTryMs = now;

    if (!g_pMsgBox) {
        g_pMsgBox = reinterpret_cast<XamShowMessageBoxUI_t>(ResolveModuleExport("xam.xex", 714u));
    }
    if (!g_pMsgBox) {
        if (!g_lastInstallFailedLogged) {
            g_lastInstallFailedLogged = true;
            LogError("[GUIDE] xam.xex@714 no disponible; panel rapido sin dialogo nativo.");
        }
        return;
    }

    for (int i = 0; i < H_COUNT; ++i) {
        if (g_hooks[i].active) continue;
        void* detour = DetourForIndex(i);
        if (!detour) continue;
        if (InstallChainedIatHook("hud.xex", "xam.xex", kHookOrdinals[i], detour, g_hooks[i])) {
            g_origAddr[i] = g_hooks[i].originalTarget;
        } else {
            g_origAddr[i] = 0u;
        }
    }
    int active = 0;
    for (int i = 0; i < H_COUNT; ++i) {
        if (g_hooks[i].active) ++active;
    }
    if (active > 0) {
        g_hooksInstalled = true;
        LogInfo("[GUIDE] Hooks IAT hud.xex listos: %d/%d (714=%d 745=%d 421=%d rename=%d).",
                active, static_cast<int>(H_COUNT),
                g_hooks[H_MSGBOX].active ? 1 : 0,
                g_hooks[H_MSGBOX_XUI].active ? 1 : 0,
                g_hooks[H_LAUNCH_TITLE_EX].active ? 1 : 0,
                (g_hooks[H_XUI_SET_TEXT].active ? 1 : 0) +
                (g_hooks[H_XUI_SEND_MSG].active ? 1 : 0) +
                (g_hooks[H_XUI_BUBBLE].active ? 1 : 0) +
                (g_hooks[H_SCENE_CREATE].active ? 1 : 0) +
                (g_hooks[H_SCENE_NAV_FIRST].active ? 1 : 0) +
                (g_hooks[H_SCENE_NAV_FWD].active ? 1 : 0));
        if (!g_hooks[H_MSGBOX].active && !g_hooks[H_MSGBOX_XUI].active) {
            LogInfo("[GUIDE] Aviso: hud.xex no importa 714/745 o su slot ya fue enlazado por otro plugin (fail-closed).");
        }
    } else if (!g_lastInstallFailedLogged) {
        g_lastInstallFailedLogged = true;
        LogInfo("[GUIDE] hud.xex aun no importa los ordinales o hay hooks ajenos (fail-closed).");
    }
}

static void UninstallHooks() {
    for (int i = 0; i < H_COUNT; ++i) {
        if (g_hooks[i].active) RestoreChainedIatHook(g_hooks[i]);
        memset(&g_hooks[i], 0, sizeof(g_hooks[i]));
        g_origAddr[i] = 0u;
    }
    g_hooksInstalled = false;
    g_lastInstallFailedLogged = false;
    g_wmcElementObj = NULL;
    g_wmcParentObj = NULL;
    g_wmcGrandParentObj = NULL;
    g_wmcListObj = NULL;
    g_wmcItemIndex = -1;
    g_wmcCurrentSel = -1;
    InterlockedExchange(&g_sliderMode, SLIDER_NONE);
    InterlockedExchange(&g_sliderDirty, 0);
    g_sliderBodyObj = NULL;
    InterlockedExchange(&g_lastOpenTriggerMs, 0);
}

// ---------------------------------------------------------------------------
// Dialogos nativos serializados en hilo pasivo.
// ---------------------------------------------------------------------------
enum {
    kPanelCancelled = -1,
    kPanelError = -2,
    kPanelTimeout = -3,
    kPanelBusy = -4,
    kPanelAccessDenied = -5
};

static const DWORD kPanelDialogTimeoutMs = 60000u;
static const DWORD kPanelResumeDelayMs = GUIDE_PANEL_RESUME_DELAY_MS;
static const DWORD kPanelCooldownMs = 600u;

static void CopyWide(wchar_t* dst, size_t cap, const wchar_t* src) {
    if (!dst || cap == 0u) return;
    size_t n = 0u;
    if (src) {
        while (src[n] != L'\0' && n + 1u < cap) {
            dst[n] = src[n];
            ++n;
        }
    }
    dst[n] = L'\0';
}

// Convierte texto UTF-8/ASCII (nombres de dispositivo y MAC del IPC, tipo char)
// a UTF-16 para mostrarlo en el dialogo. Antes se pasaba un char* a un %s de
// _snwprintf (que espera wchar_t*), lo que mostraba texto ilegible en el panel
// Bluetooth. Solo BMP; secuencias invalidas o caracteres de control -> '?'.
static void Utf8ToWideSafe(wchar_t* dst, size_t cap, const char* src) {
    if (!dst || cap == 0u) return;
    size_t o = 0u;
    if (src) {
        const unsigned char* p = reinterpret_cast<const unsigned char*>(src);
        while (*p != 0u && o + 1u < cap) {
            unsigned long cp = 0xFFFDu;
            unsigned len = 1u;
            const unsigned char c = *p;
            if (c < 0x80u) {
                cp = c;
            } else if ((c & 0xE0u) == 0xC0u && (p[1] & 0xC0u) == 0x80u) {
                cp = ((c & 0x1Fu) << 6) | (p[1] & 0x3Fu);
                len = 2u;
            } else if ((c & 0xF0u) == 0xE0u && (p[1] & 0xC0u) == 0x80u && (p[2] & 0xC0u) == 0x80u) {
                cp = ((c & 0x0Fu) << 12) | ((p[1] & 0x3Fu) << 6) | (p[2] & 0x3Fu);
                len = 3u;
            } else if ((c & 0xF8u) == 0xF0u && (p[1] & 0xC0u) == 0x80u &&
                       (p[2] & 0xC0u) == 0x80u && (p[3] & 0xC0u) == 0x80u) {
                cp = 0xFFFDu; // fuera del BMP: no representable en un wchar_t
                len = 4u;
            }
            if (cp < 0x20u || cp == 0xFFFDu || cp > 0xFFFFu) cp = L'?';
            dst[o++] = static_cast<wchar_t>(cp);
            p += len;
        }
    }
    dst[o] = L'\0';
}

static const char* PanelRcName(int rc) {
    if (rc >= 0) return "boton";
    switch (rc) {
        case kPanelCancelled: return "cancelado";
        case kPanelError: return "error";
        case kPanelTimeout: return "tiempo_agotado";
        case kPanelBusy: return "ocupado";
        case kPanelAccessDenied: return "sin_permiso";
        default: return "desconocido";
    }
}

static void LogPanelEnd(const char* result, int rc, DWORD hr, DWORD pendingMs, DWORD totalMs) {
    const int button = (rc >= 0) ? rc : -1;
    const DWORD start = static_cast<DWORD>(
        InterlockedCompareExchange(&g_openStartMs, 0, 0));
    const DWORD now = AnyLink_NowMs();
    LogInfo("[GUIDE] Panel %s rc=%d (%s) boton=%d hr=0x%08X pending_ms=%u total_ms=%u "
            "route=%s user=%u ms_desde_clic=%u.",
            result,
            rc, PanelRcName(rc), button, static_cast<unsigned>(hr),
            static_cast<unsigned>(pendingMs), static_cast<unsigned>(totalMs),
            GuideViaName(static_cast<int>(InterlockedCompareExchange(&g_openViaId, 0, 0))),
            static_cast<unsigned>(InterlockedCompareExchange(&g_openUser, 0, 0)),
            static_cast<unsigned>(start ? (now - start) : 0u));
}

static int ShowPanelDialog(const wchar_t* title, const wchar_t* text,
                           const wchar_t* const* buttons, int buttonCount,
                           bool isMainPanel = false) {
    static XOVERLAPPED s_ov;
    static MESSAGEBOX_RESULT s_res;
    static bool s_pending = false;
    // Capacidades exactas de MESSAGEBOX_PARAMS en xam.xex (kernel 17559):
    // szTitle[0x2B] (43), szText[0x180] (384), rgButtons[3][0x2B] (43).
    static wchar_t s_title[43];
    static wchar_t s_text[384];
    static wchar_t s_btnText[3][43];
    static const wchar_t* s_btnPtr[3];

    const DWORD startMs = AnyLink_NowMs();
    if (!g_pMsgBox) {
        LogPanelEnd("no_abierto", kPanelError, 0u, 0u, 0u);
        return kPanelError;
    }
    if (buttonCount < 1) {
        LogPanelEnd("no_abierto", kPanelError, 0u, 0u, AnyLink_NowMs() - startMs);
        return kPanelError;
    }
    if (buttonCount > 3) buttonCount = 3;

    if (s_pending) {
        if (!XHasOverlappedIoCompleted(&s_ov)) {
            LogPanelEnd("ocupado", kPanelBusy, 0u, 0u, AnyLink_NowMs() - startMs);
            return kPanelBusy;
        }
        s_pending = false;
    }

    if (isMainPanel) {
        const DWORD start = static_cast<DWORD>(
            InterlockedCompareExchange(&g_openStartMs, 0, 0));
        const DWORD now = AnyLink_NowMs();
        LogInfo("[GUIDE] Panel solicitud route=%s user=%u ms_desde_clic=%u scene=%ld "
                "launch=%d hidden=%d reopened=%d.",
                GuideViaName(static_cast<int>(InterlockedCompareExchange(&g_openViaId, 0, 0))),
                static_cast<unsigned>(InterlockedCompareExchange(&g_openUser, 0, 0)),
                static_cast<unsigned>(start ? (now - start) : 0u),
                static_cast<long>(InterlockedCompareExchange(&g_guideSceneVisible, 0, 0)),
                InterlockedCompareExchange(&g_guideLaunchAtMs, 0, 0) != 0 ? 1 : 0,
                InterlockedCompareExchange(&g_guideHiddenAtMs, 0, 0) != 0 ? 1 : 0,
                InterlockedCompareExchange(&g_guideReopenedAtMs, 0, 0) != 0 ? 1 : 0);
    }

    CopyWide(s_title, sizeof(s_title) / sizeof(s_title[0]), title);
    CopyWide(s_text, sizeof(s_text) / sizeof(s_text[0]), text);
    for (int i = 0; i < buttonCount; ++i) {
        CopyWide(s_btnText[i], sizeof(s_btnText[i]) / sizeof(s_btnText[i][0]),
                 buttons ? buttons[i] : L"");
        s_btnPtr[i] = s_btnText[i];
    }

    memset(&s_res, 0, sizeof(s_res));
    memset(&s_ov, 0, sizeof(s_ov));

    const DWORD user = ResolveGuideUserIndex();

    DWORD hr = ERROR_CANCELLED;
    uint32_t retries = 0u;
    for (;;) {
        memset(&s_res, 0, sizeof(s_res));
        memset(&s_ov, 0, sizeof(s_ov));
        __try {
            hr = g_pMsgBox(user, s_title, s_text, static_cast<DWORD>(buttonCount),
                           const_cast<LPCWSTR*>(s_btnPtr), 0u, 0u, &s_res, &s_ov);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            LogPanelEnd("no_abierto", kPanelError, 0u, 0u, AnyLink_NowMs() - startMs);
            return kPanelError;
        }
        const bool shut = (InterlockedCompareExchange(&g_shuttingDown, 0, 0) != 0);
        const bool en = (InterlockedCompareExchange(&g_enabled, 0, 0) != 0);
        if (GuidePanelDialogRetryPolicy::ShouldRetryOpen(static_cast<uint32_t>(hr), retries, shut, en)) {
            ++retries;
            Sleep(GUIDE_PANEL_DIALOG_RETRY_DELAY_MS);
            continue;
        }
        break;
    }
    const DWORD callElapsed = AnyLink_NowMs() - startMs;
    if (hr == ERROR_CANCELLED || hr == 0x0000065Bu) {
        LogPanelEnd("cancelado", kPanelCancelled, hr, 0u, callElapsed);
        return kPanelCancelled;
    }
    if (hr == 0x000000AAu || hr == 0x800700AAu) {
        LogPanelEnd("ocupado", kPanelBusy, hr, 0u, callElapsed);
        return kPanelBusy;
    }
    if (hr == ERROR_ACCESS_DENIED || hr == 0x80070005u) {
        LogPanelEnd("sin_permiso", kPanelAccessDenied, hr, 0u, callElapsed);
        return kPanelAccessDenied;
    }
    if (hr != ERROR_IO_PENDING && hr != ERROR_SUCCESS) {
        LogPanelEnd("error", kPanelError, hr, 0u, callElapsed);
        return kPanelError;
    }

    if (isMainPanel) {
        InterlockedExchange(&g_panelOpened, 1);
        LogInfo("[GUIDE] Panel abierto (pendiente) hr=0x%08X route=%s reintentos=%u.",
                static_cast<unsigned>(hr),
                GuideViaName(static_cast<int>(InterlockedCompareExchange(&g_openViaId, 0, 0))),
                static_cast<unsigned>(retries));
    } else if (retries > 0u) {
        LogInfo("[GUIDE] Subpanel abierto tras %u reintentos (hr=0x%08X, ms=%u).",
                static_cast<unsigned>(retries), static_cast<unsigned>(hr),
                static_cast<unsigned>(callElapsed));
    }

    s_pending = true;
    const DWORD pendingStart = AnyLink_NowMs();
    while (!XHasOverlappedIoCompleted(&s_ov)) {
        const DWORD now = AnyLink_NowMs();
        if (InterlockedCompareExchange(&g_shuttingDown, 0, 0) != 0 && (now - pendingStart) >= 500u) {
            const DWORD pendingMs = now - pendingStart;
            LogPanelEnd("cancelado", kPanelCancelled, 0u, pendingMs, AnyLink_NowMs() - startMs);
            return kPanelCancelled;
        }
        if (InterlockedCompareExchange(&g_enabled, 0, 0) == 0 && (now - pendingStart) >= 500u) {
            const DWORD pendingMs = now - pendingStart;
            LogPanelEnd("cancelado", kPanelCancelled, 0u, pendingMs, AnyLink_NowMs() - startMs);
            return kPanelCancelled;
        }
        if ((now - pendingStart) >= kPanelDialogTimeoutMs) {
            const DWORD pendingMs = now - pendingStart;
            LogPanelEnd("tiempo_agotado", kPanelTimeout, 0u, pendingMs, AnyLink_NowMs() - startMs);
            return kPanelTimeout;
        }
        FlushPendingSliderVolume();
        Sleep(15);
    }
    FlushPendingSliderVolume();
    const DWORD pendingMs = AnyLink_NowMs() - pendingStart;
    s_pending = false;

    DWORD ovResult = ERROR_CANCELLED;
    __try {
        ovResult = XGetOverlappedResult(&s_ov, NULL, TRUE);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ovResult = ERROR_CANCELLED;
    }
    Sleep(kPanelResumeDelayMs);
    int rc = kPanelError;
    if (ovResult == ERROR_SUCCESS) {
        rc = static_cast<int>(s_res.dwButtonPressed);
    } else if (ovResult == ERROR_CANCELLED || ovResult == 0x0000065Bu) {
        rc = kPanelCancelled;
    }
    LogPanelEnd(rc >= 0 ? "terminado" : PanelRcName(rc), rc, ovResult, pendingMs,
                AnyLink_NowMs() - startMs);
    return rc;
}

static bool IsHidSavedDevice(const AnyLinkIpcDevice& d) {
    if (d.isAudioDevice != 0u) return false;
    if (d.deviceKind == BT_KIND_GAMEPAD || d.deviceKind == BT_KIND_KEYBOARD ||
        d.deviceKind == BT_KIND_MOUSE) return true;
    return d.deviceKind == BT_KIND_UNKNOWN;
}

static bool RunBluetoothFlow() {
    static const wchar_t* const kTitle = L"Bluetooth";
    AnyLinkIpcStatus st;
    memset(&st, 0, sizeof(st));
    if (!AnyLink360_GetStatus(&st)) {
        const wchar_t* onlyOk[1] = { L"OK" };
        const int r0 = ShowPanelDialog(kTitle, LT(LT_GP_BT_UNAVAILABLE), onlyOk, 1);
        return r0 >= 0 || GuidePanelDialogRetryPolicy::ShouldReturnToMainPanel(r0);
    }

    int savedPos[16];
    int savedCount = 0;
    const unsigned int maxDev = (st.deviceCount < ANYLINK_IPC_MAX_DEVICES)
        ? st.deviceCount : ANYLINK_IPC_MAX_DEVICES;
    for (unsigned int i = 0u; i < maxDev && savedCount < 16; ++i) {
        if (st.devices[i].isSaved != 0u) savedPos[savedCount++] = static_cast<int>(i);
    }
    if (savedCount <= 0) {
        const wchar_t* buttons[2] = { LT(LT_GP_DISCONNECT_PADS), L"OK" };
        const int r0 = ShowPanelDialog(kTitle, LT(LT_GP_NO_SAVED), buttons, 2);
        if (r0 == 0) {
            AnyLink360_DisconnectControllers();
            return true;
        }
        return r0 >= 0 || GuidePanelDialogRetryPolicy::ShouldReturnToMainPanel(r0);
    }
    if (g_panelDevIndex < 0 || g_panelDevIndex >= savedCount) g_panelDevIndex = 0;

    for (;;) {
        memset(&st, 0, sizeof(st));
        if (!AnyLink360_GetStatus(&st)) return false;
        savedCount = 0;
        const unsigned int maxDev2 = (st.deviceCount < ANYLINK_IPC_MAX_DEVICES)
            ? st.deviceCount : ANYLINK_IPC_MAX_DEVICES;
        for (unsigned int i = 0u; i < maxDev2 && savedCount < 16; ++i) {
            if (st.devices[i].isSaved != 0u) savedPos[savedCount++] = static_cast<int>(i);
        }
        if (savedCount <= 0) return true;
        if (g_panelDevIndex >= savedCount) g_panelDevIndex = 0;
        const AnyLinkIpcDevice& d = st.devices[savedPos[g_panelDevIndex]];

        const wchar_t* buttons[3];
        int btnCount = 0;
        int switchBtn = -1;
        int disconnectPadsBtn = -1;
        buttons[btnCount++] = (d.isConnected != 0u) ? LT(LT_GP_DISCONNECT) : LT(LT_GP_CONNECT);
        if (savedCount > 1) {
            switchBtn = btnCount;
            buttons[btnCount++] = LT(LT_GP_CHANGE);
        }
        disconnectPadsBtn = btnCount;
        buttons[btnCount++] = LT(LT_GP_DISCONNECT_PADS);

        wchar_t wName[64];
        wchar_t wMac[20];
        Utf8ToWideSafe(wName, sizeof(wName) / sizeof(wName[0]), d.name[0] ? d.name : d.macStr);
        Utf8ToWideSafe(wMac, sizeof(wMac) / sizeof(wMac[0]), d.macStr);
        wchar_t body[512];
        _snwprintf(body, 511,
                   LT(LT_GP_DEVICE_FMT),
                   g_panelDevIndex + 1, savedCount,
                   wName,
                   wMac,
                   (d.isConnected != 0u) ? LT(LT_GP_CONNECTED) : LT(LT_GP_DISCONNECTED),
                   IsHidSavedDevice(d) ? L"HID" : LT(LT_GP_TYPE_AUDIO));
        body[511] = L'\0';

        int r = ShowPanelDialog(kTitle, body, buttons, btnCount);
        if (r == 0) {
            if (d.isConnected != 0u) {
                if (IsHidSavedDevice(d)) {
                    AnyLink360_DisconnectControllerMac(d.macStr);
                } else {
                    AnyLink360_DisconnectDevice();
                }
            } else {
                AnyLink360_ConnectDevice(d.macStr);
            }
            return true;
        }
        if (switchBtn >= 0 && r == switchBtn) {
            g_panelDevIndex = (g_panelDevIndex + 1) % savedCount;
            continue;
        }
        if (disconnectPadsBtn >= 0 && r == disconnectPadsBtn) {
            AnyLink360_DisconnectControllers();
            return true;
        }
        return GuidePanelDialogRetryPolicy::ShouldReturnToMainPanel(r);
    }
}

static bool RunSoundFlow() {
    for (;;) {
        if (InterlockedCompareExchange(&g_enabled, 0, 0) == 0 ||
            InterlockedCompareExchange(&g_shuttingDown, 0, 0) != 0) {
            return false;
        }
        AnyLinkIpcStatus st;
        memset(&st, 0, sizeof(st));
        AnyLinkUsbAudioStatus ust;
        memset(&ust, 0, sizeof(ust));
        AnyLink360_GetStatus(&st);
        AnyLink360_GetUsbAudioStatus(&ust);

        InterlockedExchange(&g_sliderBtVol, static_cast<LONG>(st.volumePercent));
        InterlockedExchange(&g_sliderUsbVol, static_cast<LONG>(ust.volumePercent));
        InterlockedExchange(&g_sliderBtMuted, st.muted ? 1 : 0);
        InterlockedExchange(&g_sliderUsbMuted, ust.muted ? 1 : 0);
        InterlockedExchange(&g_sliderDirty, 0);
        InterlockedExchange(&g_sliderLastKeyMs, 0);
        g_sliderBodyObj = NULL;
        InterlockedExchange(&g_sliderMode, SLIDER_SOUND);

        const wchar_t* buttons[2] = { LT(LT_GP_MUTE), LT(LT_GP_DONE) };
        wchar_t body[384];
        FormatSliderBody(body, sizeof(body) / sizeof(body[0]));

        int r = ShowPanelDialog(LT(LT_GP_VOL_TITLE), body, buttons, 2);
        FlushPendingSliderVolume();
        InterlockedExchange(&g_sliderMode, SLIDER_NONE);
        g_sliderBodyObj = NULL;

        if (r == 0) {
            const bool muteAll = !(st.muted != 0u && ust.muted != 0u);
            AnyLink360_SetMute(muteAll ? 1u : 0u);
            AnyLink360_SetUsbAudioMute(muteAll ? 1u : 0u);
            continue;
        }
        if (r == 1) {
            return true;
        }
        return GuidePanelDialogRetryPolicy::ShouldReturnToMainPanel(r);
    }
}

static bool RunMicFlow() {
    for (;;) {
        if (InterlockedCompareExchange(&g_enabled, 0, 0) == 0 ||
            InterlockedCompareExchange(&g_shuttingDown, 0, 0) != 0) {
            return false;
        }
        AnyLinkIpcStatus st;
        memset(&st, 0, sizeof(st));
        AnyLink360_GetStatus(&st);

        InterlockedExchange(&g_sliderMicVol, static_cast<LONG>(st.micVolumePercent));
        InterlockedExchange(&g_sliderMicMuted, st.micMuted ? 1 : 0);
        InterlockedExchange(&g_sliderDirty, 0);
        InterlockedExchange(&g_sliderLastKeyMs, 0);
        g_sliderBodyObj = NULL;
        InterlockedExchange(&g_sliderMode, SLIDER_MIC);

        const wchar_t* buttons[2] = { LT(LT_GP_MUTE), LT(LT_GP_DONE) };
        wchar_t body[384];
        FormatSliderBody(body, sizeof(body) / sizeof(body[0]));

        int r = ShowPanelDialog(LT(LT_GP_MIC), body, buttons, 2);
        FlushPendingSliderVolume();
        InterlockedExchange(&g_sliderMode, SLIDER_NONE);
        g_sliderBodyObj = NULL;

        if (r == 0) {
            const unsigned long curMic = static_cast<unsigned long>(InterlockedCompareExchange(&g_sliderMicVol, 0, 0));
            AnyLink360_SetMicControl(curMic, (st.micMuted != 0u) ? 0u : 1u);
            continue;
        }
        if (r == 1) {
            return true;
        }
        return GuidePanelDialogRetryPolicy::ShouldReturnToMainPanel(r);
    }
}

static int RunPanelSession() {
    int firstResult = kPanelError;
    bool firstDialog = true;
    for (;;) {
        if (InterlockedCompareExchange(&g_enabled, 0, 0) == 0 ||
            InterlockedCompareExchange(&g_shuttingDown, 0, 0) != 0) {
            return firstDialog ? kPanelCancelled : firstResult;
        }
        AnyLinkIpcStatus st;
        memset(&st, 0, sizeof(st));
        AnyLink360_GetStatus(&st);
        AnyLinkUsbAudioStatus ust;
        memset(&ust, 0, sizeof(ust));
        AnyLink360_GetUsbAudioStatus(&ust);

        wchar_t muteSuffix[48];
        if (st.micMuted) {
            _snwprintf(muteSuffix, 47, L" (%s)", LT(LT_GP_MUTE));
            muteSuffix[47] = L'\0';
        } else {
            muteSuffix[0] = L'\0';
        }
        wchar_t body[512];
        _snwprintf(body, 511,
                   LT(LT_GP_MAIN_FMT),
                   st.dongleConnected ? (st.connectedName[0] ? LT(LT_GP_ST_CONNECTED) : LT(LT_GP_ST_READY)) : LT(LT_GP_ST_NO_ADAPTER),
                   static_cast<unsigned>(st.volumePercent),
                   static_cast<unsigned>(ust.volumePercent),
                   static_cast<unsigned>(st.micVolumePercent),
                   muteSuffix);
        body[511] = L'\0';

        const wchar_t* buttons[3] = { L"Bluetooth", LT(LT_GP_SOUND), LT(LT_GP_MIC) };
        const int r = ShowPanelDialog(L"AnyLink 360", body, buttons, 3, true);
        if (firstDialog) {
            firstResult = r;
            firstDialog = false;
        }
        if (r == kPanelAccessDenied || r == kPanelBusy || r == kPanelError) {
            return r;
        }
        if (r == 0) {
            if (!RunBluetoothFlow()) return (InterlockedCompareExchange(&g_panelOpened, 0, 0) != 0) ? 0 : firstResult;
        } else if (r == 1) {
            if (!RunSoundFlow()) return (InterlockedCompareExchange(&g_panelOpened, 0, 0) != 0) ? 0 : firstResult;
        } else if (r == 2) {
            if (!RunMicFlow()) return (InterlockedCompareExchange(&g_panelOpened, 0, 0) != 0) ? 0 : firstResult;
        } else {
            return (InterlockedCompareExchange(&g_panelOpened, 0, 0) != 0) ? 0 : firstResult;
        }
    }
}

static DWORD WINAPI GuidePanelThreadProc(LPVOID) {
    while (InterlockedCompareExchange(&g_workerRunning, 0, 0) != 0 &&
           InterlockedCompareExchange(&g_shuttingDown, 0, 0) == 0) {
        if (InterlockedCompareExchange(&g_openRequest, 0, 0) != 0) {
            if (InterlockedCompareExchange(&g_enabled, 0, 0) == 0) {
                InterlockedExchange(&g_openRequest, 0);
                Sleep(20);
                continue;
            }
            const DWORD start = static_cast<DWORD>(
                InterlockedCompareExchange(&g_openStartMs, 0, 0));
            const DWORD now = AnyLink_NowMs();
            const DWORD hiddenAt = static_cast<DWORD>(
                InterlockedCompareExchange(&g_guideHiddenAtMs, 0, 0));
            const DWORD launchAt = static_cast<DWORD>(
                InterlockedCompareExchange(&g_guideLaunchAtMs, 0, 0));
            const DWORD reopenedAt = static_cast<DWORD>(
                InterlockedCompareExchange(&g_guideReopenedAtMs, 0, 0));
            const bool requireLaunch =
                InterlockedCompareExchange(&g_openRequireLaunch, 0, 0) != 0;
            const int openVia = static_cast<int>(
                InterlockedCompareExchange(&g_openViaId, 0, 0));
            const GuidePanelOpenAction openAction =
                (openVia == GUIDE_VIA_421)
                    ? GuidePanelOpenPolicy::Decide(
                          requireLaunch,
                          launchAt != 0u,
                          hiddenAt != 0u,
                          reopenedAt != 0u,
                          start ? (now - start) : 0u,
                          launchAt ? (now - launchAt) : 0u,
                          hiddenAt ? (now - hiddenAt) : 0u)
                    : GuidePanelOpenPolicy::DecideDirect(
                          reopenedAt != 0u,
                          start ? (now - start) : 0u);
            if (openAction == GUIDE_PANEL_OPEN_CANCEL) {
                LogInfo("[GUIDE] Apertura cancelada: la Guia se reabrio (route=%s, ms_desde_clic=%u).",
                        GuideViaName(static_cast<int>(
                            InterlockedCompareExchange(&g_openViaId, 0, 0))),
                        static_cast<unsigned>(start ? (now - start) : 0u));
                InterlockedExchange(&g_openRequest, 0);
                InterlockedExchange(&g_openStartMs, 0);
                InterlockedExchange(&g_guideReopenedAtMs, 0);
                Sleep(20);
                continue;
            }
            if (openAction == GUIDE_PANEL_OPEN_WAIT) {
                Sleep(20);
                continue;
            }
            if (g_cooldownUntilMs != 0u && static_cast<LONG>(now - g_cooldownUntilMs) < 0) {
                if (start == 0u || (now - start) < 1000u) {
                    Sleep(20);
                    continue;
                }
                InterlockedExchange(&g_openRequest, 0);
                continue;
            }
            LogInfo("[GUIDE] Panel apertura route=%s user=%u ms_desde_clic=%u scene=%ld "
                    "launch=%d hidden=%d reopened=%d require_launch=%d.",
                    GuideViaName(static_cast<int>(
                        InterlockedCompareExchange(&g_openViaId, 0, 0))),
                    static_cast<unsigned>(InterlockedCompareExchange(&g_openUser, 0, 0)),
                    static_cast<unsigned>(start ? (now - start) : 0u),
                    static_cast<long>(InterlockedCompareExchange(&g_guideSceneVisible, 0, 0)),
                    launchAt != 0u ? 1 : 0, hiddenAt != 0u ? 1 : 0, reopenedAt != 0u ? 1 : 0,
                    requireLaunch ? 1 : 0);
            InterlockedExchange(&g_panelOpened, 0);
            InterlockedExchange(&g_inAnyLinkUi, 1);
            int rc = kPanelError;
            __try {
                rc = RunPanelSession();
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                rc = kPanelError;
                LogError("[GUIDE] Excepcion en panel rapido: 0x%08X",
                         static_cast<unsigned>(GetExceptionCode()));
            }
            InterlockedExchange(&g_inAnyLinkUi, 0);
            const bool opened = (InterlockedCompareExchange(&g_panelOpened, 0, 0) != 0);
            const DWORD now2 = AnyLink_NowMs();
            if (!opened && (rc == kPanelAccessDenied || rc == kPanelBusy || rc == kPanelError) &&
                (start == 0u || (now2 - start) < 1000u)) {
                // Reintento breve (~1 s) si la Guia aun tenia un dialogo activo.
                Sleep(120);
                continue;
            }
            InterlockedExchange(&g_openRequest, 0);
            if (!opened) {
                LogError("[GUIDE] Mini-Panel no pudo abrirse (hr/rc=%d) tras reintentos.", rc);
            }
            g_cooldownUntilMs = now2 + kPanelCooldownMs;
        }
        Sleep(20);
    }
    InterlockedExchange(&g_inAnyLinkUi, 0);
    InterlockedExchange(&g_workerRunning, 0);
    return 0u;
}

static void EnsureWorker() {
    if (g_thread != NULL) return;
    InterlockedExchange(&g_workerRunning, 1);
    DWORD tid = 0u;
    HANDLE h = NULL;
    const DWORD st = ExCreateThread(
        &h, 0x10000u, &tid, reinterpret_cast<PVOID>(XapiThreadStartup),
        GuidePanelThreadProc, NULL, 0x02u);
    if (st < 0 || h == NULL) {
        InterlockedExchange(&g_workerRunning, 0);
        LogError("[GUIDE] No se pudo crear hilo del panel rapido (st=0x%08X).",
                 static_cast<unsigned>(st));
        g_thread = NULL;
        return;
    }
    g_thread = h;
    ResumeThread(g_thread);
    LogInfo("[GUIDE] Hilo pasivo del panel rapido creado.");
}

} // namespace

bool GuidePanel_Initialize() {
    __try {
        if (InterlockedCompareExchange(&g_inited, 1, 0) != 0) return true;
        g_shuttingDown = 0;
        g_openRequest = 0;
        g_inAnyLinkUi = 0;
        g_enabled = 0;
        g_hooksInstalled = false;
        g_lastInstallFailedLogged = false;
        g_lastInstallTryMs = 0u;
        g_cooldownUntilMs = 0u;
        g_lastWmcInterceptMs = 0;
        InterlockedExchange(&g_lastOpenTriggerMs, 0);
        InterlockedExchange(&g_openStartMs, 0);
        ResetGuideOpenSignals();
        InterlockedExchange(&g_guideSceneVisible, -1);
        InterlockedExchange(&g_openRequireLaunch, 0);
        InterlockedExchange(&g_openUser, 0xFF);
        InterlockedExchange(&g_openViaId, 0);
        InterlockedExchange(&g_panelOpened, 0);
        g_wmcElementObj = NULL;
        g_wmcParentObj = NULL;
        g_wmcGrandParentObj = NULL;
        g_wmcListObj = NULL;
        g_wmcItemIndex = -1;
        g_wmcCurrentSel = -1;
        g_panelDevIndex = 0;
        InterlockedExchange(&g_sliderMode, SLIDER_NONE);
        InterlockedExchange(&g_sliderDirty, 0);
        InterlockedExchange(&g_sliderLastKeyMs, 0);
        g_sliderBodyObj = NULL;
        g_sliderLoggedCap = false;
        g_sliderLoggedKey = false;
        g_workerRunning = 0;
        g_thread = NULL;
        memset(g_hooks, 0, sizeof(g_hooks));
        memset(g_origAddr, 0, sizeof(g_origAddr));
        g_pMsgBox = reinterpret_cast<XamShowMessageBoxUI_t>(ResolveModuleExport("xam.xex", 714u));
        if (!g_pMsgBox) {
            LogError("[GUIDE] XamShowMessageBoxUI@714 no disponible; panel rapido sin dialogo.");
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LogError("[GUIDE] Excepcion al inicializar panel: 0x%08X",
                 static_cast<unsigned>(GetExceptionCode()));
        InterlockedExchange(&g_inited, 0);
        return false;
    }
}

void GuidePanel_Shutdown() {
    __try {
        InterlockedExchange(&g_shuttingDown, 1);
        UninstallHooks();
        InterlockedExchange(&g_workerRunning, 0);
        if (g_thread) {
            WaitForSingleObject(g_thread, 1500u);
            CloseHandle(g_thread);
            g_thread = NULL;
        }
        InterlockedExchange(&g_inAnyLinkUi, 0);
        InterlockedExchange(&g_inited, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void GuidePanel_Tick() {
    if (InterlockedCompareExchange(&g_inited, 0, 0) == 0) return;
    if (InterlockedCompareExchange(&g_enabled, 0, 0) == 0) {
        if (g_hooksInstalled) UninstallHooks();
        return;
    }
    EnsureWorker();
    if (!g_hooksInstalled) {
        TryInstallHooks();
    }
}

void GuidePanel_SetEnabled(bool enabled) {
    InterlockedExchange(&g_enabled, enabled ? 1 : 0);
    if (!enabled) {
        InterlockedExchange(&g_openRequest, 0);
        InterlockedExchange(&g_openStartMs, 0);
        InterlockedExchange(&g_lastOpenTriggerMs, 0);
        ResetGuideOpenSignals();
        InterlockedExchange(&g_guideSceneVisible, -1);
        InterlockedExchange(&g_openRequireLaunch, 0);
    } else if (InterlockedCompareExchange(&g_inited, 0, 0) != 0) {
        g_lastInstallTryMs = 0u;
    }
}

bool GuidePanel_IsEnabled() {
    return InterlockedCompareExchange(&g_enabled, 0, 0) != 0;
}

bool GuidePanel_IsOpen() {
    return g_inAnyLinkUi != 0;
}

#else // !_XBOX

bool GuidePanel_Initialize() { return false; }
void GuidePanel_Shutdown() {}
void GuidePanel_Tick() {}
void GuidePanel_SetEnabled(bool) {}
bool GuidePanel_IsEnabled() { return false; }
bool GuidePanel_IsOpen() { return false; }

#endif
