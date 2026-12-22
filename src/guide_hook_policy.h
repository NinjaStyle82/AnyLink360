#pragma once

#include <stdint.h>

// Unicos ordinales de xam.xex que GuidePanel puede enganchar en la IAT de
// hud.xex. La IAT de hud.xex debe quedar virgen para 855/857/858/867/863/802/421:
// Nova/Aurora/FSD/Stealth la recorren para encadenar sus propios hooks.
static const uint32_t kGuideHudIatOrdinals[] = { 714u, 745u };
static const uint32_t kGuideHudIatOrdinalCount =
    static_cast<uint32_t>(sizeof(kGuideHudIatOrdinals) / sizeof(kGuideHudIatOrdinals[0]));

// xam.xex@855 XuiSceneCreate se encadena con su propio trampolin, nunca via IAT
// de hud.xex. Se instala despues de que el arranque haya asentado.
static const uint32_t GUIDE_SCENE_CREATE_ORDINAL = 855u;
static const uint32_t GUIDE_TRAMPOLINE_SETTLE_MS = 20000u;

static inline bool GuideHookPolicy_IsHudIatOrdinal(uint32_t ordinal) {
    return ordinal == 714u || ordinal == 745u;
}
