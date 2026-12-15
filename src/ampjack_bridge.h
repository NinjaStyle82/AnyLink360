#pragma once

#include "bt_chipset_db.h"

struct HidPadState;

// Lifecycle hooks called from AnyLink 360 main loop
void AmpJack_Initialize(bool safeMode);
void AmpJack_StartHooksAndThreads();
void AmpJack_TickPassive();
void AmpJack_Shutdown();

// USBD routing (called on USBD DPC at DISPATCH_LEVEL from usb_bt_driver.cpp)
bool AmpJack_MatchDevice(const unsigned char* ifDesc, const unsigned char* devDesc);
int  AmpJack_ConsumePendingMatch(u16 vid, u16 pid); // 0 = none, 1 = wired GIP, 2 = wireless MT76
void AmpJack_AddDevice(void* deviceNode, int matchKind);
bool AmpJack_IsDevice(void* deviceNode);
void AmpJack_RemoveDevice(void* deviceNode);

// Virtual XInput slot interface (slots 0..3)
bool AmpJack_IsSlotReady(int slot);
bool AmpJack_GetSlotPadState(int slot, HidPadState& out);
void AmpJack_SetSlotRumble(int slot, u8 left, u8 right);
bool AmpJack_ConsumeSlotGuide(int slot);
void AmpJack_OnPadUnbinding(int slot);

// Game audio MEC tap interface (called from audio_capture.cpp MecAudioCallback)
bool AmpJack_NeedsMecAudio();
void AmpJack_OnMecFrame6ch(const unsigned int* planar6chBeF32);

#ifdef __cplusplus
extern "C" {
#endif
int AmpJack_IsIsochActive(void);
#ifdef __cplusplus
}
#endif
