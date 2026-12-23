#pragma once

// Título que usa GodStix para ejecutar sus juegos en la nube. Mientras esté
// activo se pausan los hooks opcionales de overlay/Guía/voz/MEC; el resto del
// plugin (Ethernet, Bluetooth, HID y mapeo de mandos) sigue funcionando.
static inline bool CloudCompat_IsGodStixCloudTitle(unsigned int titleId) {
    return titleId == 0xFFFF011Du;
}
