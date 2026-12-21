// AnyLink 360 Fase E2: simbolos de compatibilidad para CUsbEnet/NetUsb360.
#include "stdafx.h"
#include "UsbEnetChipset.h"


namespace Main {
    BOOL Devkit = FALSE;
    BOOL Exiting = FALSE;
    volatile LONG InitState = 0;

    CEnetAddr* GetKernelTitleEthernetAddress() {
        // g_NicEmac (kernels 17559) + 0x0C = direccion Ethernet del titulo.
        return reinterpret_cast<CEnetAddr*>(0x801864B8u + 0x0Cu);
    }

    CEnetAddr* GetKernelDebugEthernetAddress() {
        return NULL; // retail 17559 no expone el slot debug de XNet
    }
}

void UsbEnetCompat_UpdateTick() {
    // El reloj real se consulta con AnyLink_NowMs() en CUsbEnet/CUsbEnet.h;
    // no se mantiene ningun KeTimeStampBundle local que pueda colisionar.
}
