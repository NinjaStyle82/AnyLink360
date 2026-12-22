#include "stdafx.h"
#include "UsbEnetChipset.h"
#include "EnetInitDiag.h"

VOID __fastcall UsbEnetNicAddInternalStats(PNIC_STATS Stats) {
    g_UsbEnet.NicBaseAddInternalStats(&g_UsbEnet, Stats);
}

NTSTATUS __fastcall UsbEnetNicUpdateMcastMembership(CEnetAddr* Address, DWORD Membership) {
    return g_UsbEnet.NicUpdateMcastMembership(Address, Membership);
}

DWORD __fastcall UsbEnetNicGetLinkState() {
    return g_UsbEnet.NicGetLinkState();
}

VOID __fastcall UsbEnetNicFlushXmitQueue(CNicUser* User) {
    g_UsbEnet.NicFlushXmitQueue(User);
}

VOID __fastcall UsbEnetNicXmit(CNicUser* User, DWORD Queue, PBYTE Buffer, DWORD Length, PVOID Context) {
    g_UsbEnet.NicXmit(User, Queue, Buffer, Length, Context);
}

VOID UsbEnetDriverEntry() {
    g_UsbEnet.DriverEntry();
}

VOID __fastcall UsbEnetNicAttachUser(CNicUser* User) {
    g_UsbEnet.NicAttachUser(User);
}

BOOL __fastcall UsbEnetNicDetachUser(CNicUser* User) {
    return g_UsbEnet.NicDetachUser(User);
}

NTSTATUS __fastcall UsbEnetNicDoSetOpt(CNicUser* User, DWORD Option, const PBYTE OptionValue, DWORD OptionLength, PDWORD Result) {
    return g_UsbEnet.NicDoSetOpt(User, Option, OptionValue, OptionLength, Result);
}

NTSTATUS __fastcall UsbEnetNicDoGetOpt(CNicUser* User, DWORD Option, PBYTE OptionValue, PDWORD OptionLength, PDWORD Result) {
    return g_UsbEnet.NicDoGetOpt(User, Option, OptionValue, OptionLength, Result);
}

VOID __fastcall UsbEnetNicSetUnicastAddress(CEnetAddr* Address, DWORD AddressSlot) {
    g_UsbEnet.NicSetUnicastAddress(Address, AddressSlot);
}

VOID __fastcall UsbEnetBeginPowerDownAndClose() {
    g_UsbEnet.BeginPowerDownAndClose();
}

BOOL __fastcall UsbEnetIsPowerDownComplete() {
    return g_UsbEnet.IsPowerDownComplete();
}

DWORD __fastcall UsbEnetGetReceiveInFlightCount() {
    return g_UsbEnet.GetReceiveInFlightCount();
}

NTSTATUS UsbEnetAddDevice(PUSBD_DEVICE_NODE DeviceNode, CUsbEnetChipset* Chipset,
                          NTSTATUS RejectStatus, volatile LONG* RemoveRequest,
                          const USBENET_CUSTOM_ENDPOINTS* CustomEndpoints) {
    if (KeGetCurrentIrql() != PASSIVE_LEVEL || DeviceNode == NULL)
        return STATUS_UNSUCCESSFUL;

    g_enetDiagAddStage = 1;
    g_enetDiagAddStatus = 0;
    g_enetDiagAddCompleteReturned = 0;
    g_enetDiagOpenDefaultStatus = 0;
    g_enetDiagOpenInterruptStatus = 0;
    g_enetDiagOpenReceiveStatus = 0;
    g_enetDiagOpenTransmitStatus = 0;
    g_enetDiagInitStep = 0;
    g_enetDiagInitResult = 0;

    USB_ENDPOINT_DESCRIPTOR InterruptEndpoint = {0}, ReceiveEndpoint = {0}, TransmitEndpoint = {0};
    PVOID Buffer = NULL;
    NTSTATUS Status = RejectStatus;
    if (NT_SUCCESS(Status)) {
        __try {
            if (CustomEndpoints != NULL) {
                if (Chipset == NULL || (Chipset->UsesInterruptLinkStatus() && !CustomEndpoints->HasInterrupt)) {
                    g_enetDiagAddStage = 2;
                    Status = STATUS_UNSUCCESSFUL;
                } else {
                    if (CustomEndpoints->HasInterrupt) InterruptEndpoint = CustomEndpoints->Interrupt;
                    ReceiveEndpoint = CustomEndpoints->Receive;
                    TransmitEndpoint = CustomEndpoints->Transmit;
                    Buffer = MmAllocatePhysicalMemory(2, PhysicalBufferSize, 4);
                    if (Buffer != NULL)
                        ZeroMemory(Buffer, PhysicalBufferSize);
                    else {
                        g_enetDiagAddStage = 5;
                        Status = STATUS_INSUFFICIENT_RESOURCES;
                    }
                }
            } else {
                const PUSB_ENDPOINT_DESCRIPTOR Interrupt = UsbdGetEndpointDescriptor(DeviceNode, 0, 3, 1);
                const PUSB_ENDPOINT_DESCRIPTOR Receive = UsbdGetEndpointDescriptor(DeviceNode, 0, 2, 1);
                const PUSB_ENDPOINT_DESCRIPTOR Transmit = UsbdGetEndpointDescriptor(DeviceNode, 0, 2, 0);
                if (Chipset == NULL || (Chipset->UsesInterruptLinkStatus() && Interrupt == NULL)) {
                    g_enetDiagAddStage = 2;
                    Status = STATUS_UNSUCCESSFUL;
                } else if (Receive == NULL || Transmit == NULL) {
                    g_enetDiagAddStage = Receive == NULL ? 3 : 4;
                    Status = STATUS_UNSUCCESSFUL;
                } else {
                    if (Interrupt != NULL) InterruptEndpoint = *Interrupt;
                    ReceiveEndpoint = *Receive;
                    TransmitEndpoint = *Transmit;
                    // Init toma NicLock y eleva IRQL. Preparar el buffer DMA antes.
                    Buffer = MmAllocatePhysicalMemory(2, PhysicalBufferSize, 4);
                    if (Buffer != NULL)
                        ZeroMemory(Buffer, PhysicalBufferSize);
                    else {
                        g_enetDiagAddStage = 5;
                        Status = STATUS_INSUFFICIENT_RESOURCES;
                    }
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            Status = static_cast<NTSTATUS>(GetExceptionCode());
        }
    }

    if (NT_SUCCESS(Status) && InterlockedCompareExchange(RemoveRequest, 0, 0) != 0)
        Status = STATUS_DEVICE_REMOVED;
    if (NT_SUCCESS(Status) && g_UsbEnet.AllocDeviceExtension() == NULL)
        Status = STATUS_DEVICE_BUSY;
    if (NT_SUCCESS(Status)) {
        g_UsbEnetChipset = Chipset;
        g_UsbEnet.PhysicalMemory = Buffer;
        g_UsbEnet.DeviceNode = DeviceNode;
        DeviceNode->DeviceExtension = &g_UsbEnet;
        g_enetDiagAddStage = 6;
    } else if (Buffer != NULL) {
        MmFreePhysicalMemory(2, reinterpret_cast<DWORD>(Buffer));
    }

    // Completar exactamente una vez con el nodo y el driver originales.
    // Init abre los endpoints despues del acuse de alta, como el motor original.
    g_enetDiagAddStatus = Status;
    UsbdAddDeviceComplete(DeviceNode, Status);
    g_enetDiagAddCompleteReturned = 1;
    if (!NT_SUCCESS(Status)) return Status;
    g_enetDiagAddStage = 7;

    if (CustomEndpoints != NULL && CustomEndpoints->BeforeInit != NULL) {
        if (!CustomEndpoints->BeforeInit(DeviceNode, CustomEndpoints->BeforeInitContext)) {
            g_enetDiagInitResult = 5;
            return STATUS_UNSUCCESSFUL;
        }
    }

    CUsbEnet::InitDeviceExtension(&g_UsbEnet, DeviceNode, &InterruptEndpoint, &ReceiveEndpoint, &TransmitEndpoint);
    g_enetDiagAddStage = 8;
    switch (g_enetDiagInitResult) {
        case 0: return STATUS_SUCCESS;
        case 1: Status = g_enetDiagOpenDefaultStatus; break;
        case 2: Status = g_enetDiagOpenInterruptStatus; break;
        case 3: Status = g_enetDiagOpenReceiveStatus; break;
        case 4: Status = g_enetDiagOpenTransmitStatus; break;
    }
    return NT_SUCCESS(Status) ? STATUS_UNSUCCESSFUL : Status;
}

VOID __fastcall UsbEnetRemoveDevice(PUSBD_DEVICE_NODE DeviceNode) {
    if (KeGetCurrentIrql() == PASSIVE_LEVEL && DeviceNode != NULL &&
        g_UsbEnet.DeviceNode == DeviceNode && DeviceNode->DeviceExtension == &g_UsbEnet)
        CUsbEnet::BeginRemoveDeviceExtension(&g_UsbEnet);
}
