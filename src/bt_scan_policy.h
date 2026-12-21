#pragma once

// Reglas puras de convivencia radio/escaneo (probadas en tests host).
// Un solo escaneo a la vez: BR/EDR Inquiry y BLE nunca se solapan; con A2DP/
// AVDTP/HFP activo o pagina de conexion en curso no se lanza BLE ni Inquiry.
enum BtScanWorkerAction {
    BT_SCAN_ACTION_NONE = 0,
    BT_SCAN_ACTION_RUN = 1,
    BT_SCAN_ACTION_DEFER = 2,
    BT_SCAN_ACTION_REQUEUE = 3
};

struct BtScanPolicy {
    static bool RadioBusy(bool bleHogpActive, bool streamActive, bool inquiryActive,
                          bool scoConnected, bool audioBusy, bool hidPagePending) {
        return bleHogpActive || streamActive || inquiryActive ||
               scoConnected || audioBusy || hidPagePending;
    }

    static bool ShouldStartBle(bool bleEnabled, bool bleHogpActive, bool streamActive,
                               bool inquiryActive, bool scoConnected, bool audioBusy,
                               bool hidPagePending, bool bleScanning, unsigned retryMs) {
        if (!bleEnabled || bleScanning) return false;
        if (RadioBusy(bleHogpActive, streamActive, inquiryActive,
                      scoConnected, audioBusy, hidPagePending)) return false;
        return retryMs >= 5000u;
    }

    static bool ShouldDeferInquiry(bool streamActive, bool audioBusy) {
        return streamActive || audioBusy;
    }

    // Consume los flags del worker HCI:
    //  - `requested` solo puede venir de una peticion explicita (usuario,
    //    Manager o IPC) o de promover UNA vez un `deferred` previo.
    //  - En IDLE (sin requested y sin deferred) NO se activa nada: nunca se
    //    auto-dispara HCI_Inquiry por el mero paso del bucle.
    //  - `deferred` se limpia siempre que se consume/promueve.
    static int WorkerConsume(bool& requested, bool& deferred, bool scanning,
                             bool streamActive, bool audioBusy, long backoffRemainingMs) {
        if (requested) {
            requested = false;
            if (ShouldDeferInquiry(streamActive, audioBusy) || backoffRemainingMs < 0) {
                deferred = true;
                return BT_SCAN_ACTION_DEFER;
            }
            if (scanning) return BT_SCAN_ACTION_NONE;
            deferred = false;
            return BT_SCAN_ACTION_RUN;
        }
        if (deferred) {
            if (!ShouldDeferInquiry(streamActive, audioBusy) && backoffRemainingMs >= 0) {
                deferred = false;
                requested = true;
                return BT_SCAN_ACTION_REQUEUE;
            }
        }
        return BT_SCAN_ACTION_NONE;
    }
};
