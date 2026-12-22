#pragma once

// Politicas puras de estabilidad HID USB, handshake Switch Pro (#55) y
// reutilizacion segura de slots virtuales XInput (sin dependencias de XDK).
// Compartidas entre el plugin (MSVC PPC) y las pruebas host.

#include <stdint.h>

enum HidCloseAction {
    HID_CLOSE_WAIT       = 0,
    HID_CLOSE_PROCEED    = 1,
    HID_CLOSE_QUARANTINE = 2
};

struct HidClosePolicy {
    // Espera a que terminen todas las transferencias en vuelo (IN/OUT/CTRL/cbDepth)
    // antes de cerrar endpoints. Si excede el tiempo maximo, pasa a CUARENTENA
    // (fail-closed): NUNCA continua hacia RemoveDeviceComplete con TRBs vivos.
    static int EvaluateTransferWait(bool anyTransferBusy,
                                    uint32_t elapsedMs,
                                    uint32_t timeoutMs) {
        if (!anyTransferBusy) return HID_CLOSE_PROCEED;
        if (elapsedMs >= timeoutMs) return HID_CLOSE_QUARANTINE;
        return HID_CLOSE_WAIT;
    }

    // Espera el acuse de cierre de cada endpoint (epIn / epOut / ep0).
    // Si un endpoint no completa su cierre a tiempo, pasa a CUARENTENA:
    // NUNCA salta el cierre ni llama a UsbdRemoveDeviceComplete con endpoints abiertos.
    static int EvaluateEndpointCloseWait(bool closeDone,
                                         uint32_t stepElapsedMs,
                                         uint32_t stepTimeoutMs) {
        if (closeDone) return HID_CLOSE_PROCEED;
        if (stepElapsedMs >= stepTimeoutMs) return HID_CLOSE_QUARANTINE;
        return HID_CLOSE_WAIT;
    }

    // Solo es seguro completar UsbdRemoveDeviceComplete cuando USBD solicito
    // la retirada, no queda ningun TRB activo y todos los endpoints cerraron.
    static bool CanCompleteUsbdRemove(bool allTransfersIdle,
                                      bool allEndpointsClosed,
                                      bool usbdRequestedRemove) {
        return allTransfersIdle && allEndpointsClosed && usbdRequestedRemove;
    }
};

// Enfriamiento tras desvincular un slot virtual XInput antes de reutilizar
// el mismo (uid, ctx) para otro mando (ej. desconectar PS5 + conectar Series S
// con 3 mandos 360 originales activos). Da tiempo a XAM a terminar el unbind.
struct XvSlotRebindPolicy {
    static const uint32_t kDefaultCooldownMs = 200u;

    static bool CanReuseSlot(uint32_t unbindAtMs, uint32_t nowMs,
                             uint32_t cooldownMs = kDefaultCooldownMs) {
        if (unbindAtMs == 0u) return true;
        return static_cast<int32_t>(nowMs - unbindAtMs) >= static_cast<int32_t>(cooldownMs);
    }
};

// Maquina de estados no bloqueante para handshake USB de Nintendo Switch Pro
// y clones (NexiGo NS32, issue #55). Arma Interrupt IN ANTES de enviar 80 02
// y 80 04, evitando llenar el FIFO IN y provocar reinicios USB en bucle.
enum SwitchProHsState {
    SW_HS_IDLE      = 0,
    SW_HS_WAIT_INIT = 1,
    SW_HS_SENT_02   = 2,
    SW_HS_SENT_04   = 3,
    SW_HS_DONE      = 4
};

enum SwitchProHsAction {
    SW_HS_ACT_NONE           = 0,
    SW_HS_ACT_SEND_02        = 1,
    SW_HS_ACT_SEND_04        = 2,
    SW_HS_ACT_SEND_FULL_MODE = 3
};

struct SwitchProHandshakePolicy {
    static const uint32_t kWaitInitGraceMs  = 60u;
    static const uint32_t kWait02GraceMs    = 80u;
    static const uint32_t kFullModeDelayMs  = 800u;
    static const uint32_t kFullModeRetryMs  = 1200u;
    static const uint8_t  kMaxFullRetries   = 3u;

    // Steam Controller y Switch Pro no deben publicar pad.valid=1 hasta recibir
    // un reporte real decodificado (evita jugadores fantasma P2..P4 en reconexion).
    static bool ShouldStartPadValid(uint8_t hidFamily) {
        // HID_FAMILY_SWITCH_PRO = 3, HID_FAMILY_STEAM = 12
        return (hidFamily != 3u && hidFamily != 12u);
    }

    static int OnInputReport(uint8_t& state, uint8_t reportId, uint8_t subCode,
                             bool& fullReceived) {
        if (reportId == 0x30u) {
            fullReceived = true;
            state = SW_HS_DONE;
            return SW_HS_ACT_NONE;
        }
        if (state == SW_HS_WAIT_INIT) {
            if (reportId == 0x81u || reportId == 0x3Fu || reportId == 0x21u) {
                state = SW_HS_SENT_02;
                return SW_HS_ACT_SEND_02;
            }
        } else if (state == SW_HS_SENT_02) {
            if (reportId == 0x81u && (subCode == 0x02u || subCode == 0x01u || subCode == 0x03u)) {
                state = SW_HS_SENT_04;
                return SW_HS_ACT_SEND_04;
            }
        }
        return SW_HS_ACT_NONE;
    }

    static int OnTick(uint8_t& state, bool fullReceived,
                      uint32_t stateElapsedMs, uint8_t& fullRetries) {
        if (fullReceived || state == SW_HS_DONE || state == SW_HS_IDLE) {
            return SW_HS_ACT_NONE;
        }
        if (state == SW_HS_WAIT_INIT && stateElapsedMs >= kWaitInitGraceMs) {
            state = SW_HS_SENT_02;
            return SW_HS_ACT_SEND_02;
        }
        if (state == SW_HS_SENT_02 && stateElapsedMs >= kWait02GraceMs) {
            state = SW_HS_SENT_04;
            return SW_HS_ACT_SEND_04;
        }
        if (state == SW_HS_SENT_04) {
            const uint32_t neededMs = (fullRetries == 0u) ? kFullModeDelayMs : kFullModeRetryMs;
            if (fullRetries < kMaxFullRetries && stateElapsedMs >= neededMs) {
                ++fullRetries;
                return SW_HS_ACT_SEND_FULL_MODE;
            }
        }
        return SW_HS_ACT_NONE;
    }
};
