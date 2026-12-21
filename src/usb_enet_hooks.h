#pragma once

#include <stddef.h>

bool UsbEnetHooks_Install(char* conflictOut, size_t conflictCap);
bool UsbEnetHooks_ActivateInterface();
void UsbEnetHooks_DeactivateInterface();
void UsbEnetHooks_Remove();
bool UsbEnetHooks_VerifyAndDegrade(char* conflictOut, size_t conflictCap);
bool UsbEnetHooks_IsInstalled();
bool UsbEnetHooks_IsInterfaceActive();
bool UsbEnetHooks_ConsumeFault();
void UsbEnetHooks_AttachExistingUsers();
void UsbEnetHooks_DrainTrace();
bool UsbEnetHooks_ValidateKernelTargets(char* conflictOut, size_t conflictCap);
