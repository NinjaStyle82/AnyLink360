#pragma once

// Politica pura para abrir el panel de AnyLink cuando la Guia ya termino de
// cerrarse. No depende de un Sleep fijo: usa las senales de los hooks XUI
// (escena oculta, lanzamiento WMC interceptado, reapertura de la Guia) y
// deja un timeout de seguridad.
#include <stdint.h>

enum GuidePanelOpenAction {
    GUIDE_PANEL_OPEN_WAIT = 0,
    GUIDE_PANEL_OPEN_NOW,
    GUIDE_PANEL_OPEN_CANCEL
};

static const uint32_t GUIDE_PANEL_HIDDEN_SETTLE_MS = 80u;
static const uint32_t GUIDE_PANEL_DIRECT_SETTLE_MS = 150u;
static const uint32_t GUIDE_PANEL_LAUNCH_FALLBACK_MS = 700u;
static const uint32_t GUIDE_PANEL_OPEN_TIMEOUT_MS = 2500u;
static const uint32_t GUIDE_PANEL_RESUME_DELAY_MS = 260u;
static const uint32_t GUIDE_PANEL_DIALOG_RETRY_DELAY_MS = 100u;
static const uint32_t GUIDE_PANEL_DIALOG_MAX_RETRIES = 16u;

// Politica pura de reintento al encadenar dialogos XamShowMessageBoxUI:
// cuando se cierra el panel principal (o un subpanel), hud.xex/XAM tarda
// ~150-400 ms en desmontar la escena anterior y responde ERROR_ACCESS_DENIED
// (0x5) o ERROR_BUSY (0xAA) si el siguiente dialogo se abre enseguida.
struct GuidePanelDialogRetryPolicy {
    static bool IsTransientOpenError(uint32_t hr) {
        return hr == 0x00000005u || hr == 0x80070005u ||
               hr == 0x000000AAu || hr == 0x800700AAu;
    }

    static bool ShouldRetryOpen(uint32_t hr, uint32_t retriesDone,
                                bool shuttingDown, bool enabled) {
        if (shuttingDown || !enabled) return false;
        if (retriesDone >= GUIDE_PANEL_DIALOG_MAX_RETRIES) return false;
        return IsTransientOpenError(hr);
    }

    // Pulsar B (kPanelCancelled == -1) dentro de un subpanel regresa al panel
    // principal de AnyLink en vez de expulsar al menu principal de la Guia.
    static bool ShouldReturnToMainPanel(int subRc) {
        return subRc == -1;
    }
};

struct GuidePanelOpenPolicy {
    // Impide que los hooks 745/714 intercepten el propio dialogo de AnyLink
    // cuando hud.xex procesa FE/2100D desde XamShowMessageBoxUI (causa real
    // del panel en blanco + timeout de 60 s).
    static bool ShouldInterceptMessageBox(bool enabled,
                                          bool inOwnUi,
                                          bool matchesWmcPrompt) {
        return enabled && !inOwnUi && matchesWmcPrompt;
    }

    // Ruta 745/714/863/802 cancela limpiamente el aviso WMC sin esperar 421:
    // tras un asentamiento corto (150 ms) abre directamente nuestro dialogo
    // XamShowMessageBoxUI sobre la Guia (hud.xex lo atiende en ~136 ms).
    static GuidePanelOpenAction DecideDirect(bool reopened,
                                             uint32_t sinceClickMs) {
        if (reopened) return GUIDE_PANEL_OPEN_CANCEL;
        if (sinceClickMs >= GUIDE_PANEL_DIRECT_SETTLE_MS) {
            return GUIDE_PANEL_OPEN_NOW;
        }
        return GUIDE_PANEL_OPEN_WAIT;
    }

    // requireLaunch: ruta que espera lanzamiento interceptado (421) y cierre
    //   de la Guia antes de abrir, con fallback y timeout de seguridad.
    // launchSeen/hiddenSeen/reopened: senales observadas por los hooks XUI.
    // since*Ms: tiempo transcurrido desde cada senal.
    static GuidePanelOpenAction Decide(bool requireLaunch,
                                       bool launchSeen,
                                       bool hiddenSeen,
                                       bool reopened,
                                       uint32_t sinceClickMs,
                                       uint32_t sinceLaunchMs,
                                       uint32_t sinceHiddenMs) {
        if (reopened) return GUIDE_PANEL_OPEN_CANCEL;

        if (requireLaunch && !launchSeen) {
            if (sinceClickMs >= GUIDE_PANEL_OPEN_TIMEOUT_MS) return GUIDE_PANEL_OPEN_NOW;
            return GUIDE_PANEL_OPEN_WAIT;
        }

        if (hiddenSeen && sinceHiddenMs >= GUIDE_PANEL_HIDDEN_SETTLE_MS) {
            return GUIDE_PANEL_OPEN_NOW;
        }
        if (launchSeen && sinceLaunchMs >= GUIDE_PANEL_LAUNCH_FALLBACK_MS) {
            return GUIDE_PANEL_OPEN_NOW;
        }
        if (sinceClickMs >= GUIDE_PANEL_OPEN_TIMEOUT_MS) {
            return GUIDE_PANEL_OPEN_NOW;
        }
        return GUIDE_PANEL_OPEN_WAIT;
    }
};
