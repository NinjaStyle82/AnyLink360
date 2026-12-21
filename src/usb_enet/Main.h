// AnyLink 360 Fase E2: capa de integracion del motor CUsbEnet / NetUsb360.
// El nucleo portado conserva sus nombres y creditos originales (GPL-2.0).
#pragma once

#include <xtl.h>

#ifndef DEVKIT_ONLY
#define DEVKIT_ONLY 0
#endif

#ifndef _TRAP
#define _TRAP 0
#endif

// Via estable: 24 KiB RX + entrega por lotes. Nada de acksmall/agregacion TX.
#ifndef USBENET_DEBUG
#define USBENET_DEBUG 0
#endif
#ifndef USBENET_PERF_LOGGING
#define USBENET_PERF_LOGGING 0
#endif
#ifndef USBENET_CONNECTION_LOGGING
#define USBENET_CONNECTION_LOGGING 0
#endif
#ifndef USBENET_AX88179_TX_AGGREGATION
#define USBENET_AX88179_TX_AGGREGATION 0
#endif
#ifndef USBENET_COALESCE_TITLE_SMALL_FRAMES
#define USBENET_COALESCE_TITLE_SMALL_FRAMES 0
#endif
#ifndef USBENET_TX_AGGREGATE_SMALL_ONLY
#define USBENET_TX_AGGREGATE_SMALL_ONLY 0
#endif
#ifndef USBENET_AX88179_RX_26K
#define USBENET_AX88179_RX_26K 0
#endif
#ifndef USBENET_AX88179_RX_32K_UNTESTED
#define USBENET_AX88179_RX_32K_UNTESTED 0
#endif
#ifndef USBENET_RECOVER_AFTER_TIMER_GAP
#define USBENET_RECOVER_AFTER_TIMER_GAP 1
#endif
#ifndef USBENET_TIMER_GAP_RECOVERY_MS
#define USBENET_TIMER_GAP_RECOVERY_MS 5000
#endif

// El plugin AnyLink 360 nunca importa xbdm; los logs de depuracion del
// driver portado quedan silenciados (el diagnostico real va por IPC).
#ifndef DbgPrint
#define DbgPrint(...) ((void)0)
#endif

#define USBENET_PERF_PRINT(...) ((void)0)
#define USBENET_CONNECTION_PRINT(...) ((void)0)

enum USBENET_RECOVERY_STATE {
    UsbEnetRecoveryIdle = 0,
    UsbEnetRecoveryRequested = 1,
    UsbEnetRecoveryDrainingRx = 2,
    UsbEnetRecoveryReinitializing = 3,
    UsbEnetRecoveryComplete = 4,
    UsbEnetRecoverySuppressed = 5,
    UsbEnetRecoveryFailed = 6
};

enum USBENET_RECOVERY_REASON {
    UsbEnetRecoveryReasonNone = 0,
    UsbEnetRecoveryReasonKdCommand = 1,
    UsbEnetRecoveryReasonInvalidFullAggregate = 2,
    UsbEnetRecoveryReasonTrailerOnlyStorm = 3,
    UsbEnetRecoveryReasonTimerGap = 4
};

#define UsbEnetDirectXmitEnabled() (EnableDispatchLevelDirectXmit != 0)
#define UsbEnetPerfPeriodMilliseconds() ThroughputStatsPeriod

namespace Main {
    extern BOOL Devkit;
    extern BOOL Exiting;
    extern volatile LONG InitState;
    CEnetAddr* GetKernelTitleEthernetAddress();
    CEnetAddr* GetKernelDebugEthernetAddress();
}
