#pragma once

// Un fetch de pantalla solo puede convertirse en g_pic (FS_OWN) si ademas de
// info[0] y del tipo 2 pasa la decodificacion completa. Aceptarlo con base
// 0x00000000 envenenaba g_pic al cambiar de titulo y el overlay ya no dibujaba.
static inline int HudFetchPolicy_CanTakeOwn(unsigned int info0,
                                            unsigned int fetch0,
                                            int decodeOk) {
    return info0 != 0u && (fetch0 & 3u) == 2u && decodeOk != 0;
}
