#pragma once

// Diagnostico compartido (sin cambiar el ABI de CUsbEnet): ultimo estado de la
// secuencia AddDevice/Init del adaptador Ethernet. UsbdAddDeviceComplete
// devuelve void: se distingue el estado enviado de si la llamada retorno.
extern "C" {
extern volatile long g_enetDiagAddStage;
extern volatile long g_enetDiagAddStatus;
extern volatile long g_enetDiagAddCompleteReturned;
extern volatile long g_enetDiagOpenDefaultStatus;
extern volatile long g_enetDiagOpenInterruptStatus;
extern volatile long g_enetDiagOpenReceiveStatus;
extern volatile long g_enetDiagOpenTransmitStatus;
extern volatile long g_enetDiagInitStep;
extern volatile long g_enetDiagInitResult;
}
