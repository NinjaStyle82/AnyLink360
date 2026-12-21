#pragma once

// Politicas puras A2DP (compartidas con tests host):
// - guard anti HCI_Create_Connection duplicado sobre un MAC con ACL/AVDTP/HID activo;
// - transicion de titulo con silencio SBC valido y RTP/timestamp continuo;
// - telemetria ligera periodica mientras stream=1.
#include <stdint.h>

static const uint32_t A2DP_TITLE_SILENCE_PAUSE_MS = 4500u;
static const uint32_t A2DP_TELEMETRY_INTERVAL_MS = 5000u;
static const uint32_t A2DP_SBC_SAMPLES_PER_FRAME = 128u;
static const uint32_t A2DP_MAX_SILENCE_FRAMES = 8u;

struct A2dpDuplicateConnectPolicy {
    // Nunca paginar (HCI_Create_Connection) a un MAC que ya tiene ACL/AVDTP o
    // un HID conectado/pendiente: evita cancelar el stream con CancelOrDisconnect.
    static bool ShouldBlock(bool sameActiveAcl, bool samePendingAcl,
                            bool samePendingHid, bool hidConnectedSameMac) {
        return sameActiveAcl || samePendingAcl || samePendingHid || hidConnectedSameMac;
    }
};

struct A2dpTitleTransitionPolicy {
    static bool ShouldStartPause(bool streamActive, bool pauseActive,
                                 uint32_t lastTitle, uint32_t currentTitle) {
        return streamActive && !pauseActive && lastTitle != currentTitle;
    }

    static bool IsPauseActive(uint32_t nowMs, uint32_t pauseUntilMs, bool execLoaded) {
        if (pauseUntilMs == 0u) return false;
        if (static_cast<int32_t>(nowMs - pauseUntilMs) < 0) return true;
        return !execLoaded;
    }

    // Durante la pausa se envia SBC de silencio valido al mismo ritmo: mantiene
    // AVDTP y el RTP/timestamp continuo sin depender de AVDTP SUSPEND del sink.
    static bool UseSilenceSbc(bool inTitlePause) {
        return inTitlePause;
    }

    static uint32_t PacketTimestampDelta(uint32_t encodedFrames) {
        return encodedFrames * A2DP_SBC_SAMPLES_PER_FRAME;
    }
};

struct A2dpTelemetryPolicy {
    static bool IsDue(uint32_t nowMs, uint32_t lastLogMs,
                      uint32_t intervalMs = A2DP_TELEMETRY_INTERVAL_MS) {
        if (lastLogMs == 0u) return true;
        return static_cast<uint32_t>(nowMs - lastLogMs) >= intervalMs;
    }
};
