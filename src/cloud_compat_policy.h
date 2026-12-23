#pragma once

// Una sesión de juego en la nube de GodStix empieza por la tienda
// (0x05AB81F0) o por su lanzador (0xFFFF011D). NexusPlay parte de su título
// 0xFFFE4E50 (XboxGameLibrary.exe). El juego real que se lance después puede
// tener cualquier TitleID (el log real vio 0x5454084E), así que no se usa una
// lista cerrada de juegos. La compatibilidad permanece activa durante toda la
// sesión y solo se suelta al volver a un dashboard/Aurora.
static inline bool CloudCompat_IsGodStixEntry(unsigned int titleId) {
    return titleId == 0x05AB81F0u || titleId == 0xFFFF011Du ||
           titleId == 0xFFFE4E50u;
}

static inline bool CloudCompat_IsDashboardTitle(unsigned int titleId) {
    return titleId == 0xF5D10000u || titleId == 0xFFFE07D1u;
}

static inline bool CloudCompat_NextActive(bool active, unsigned int titleId) {
    if (active)
        return !CloudCompat_IsDashboardTitle(titleId);
    return CloudCompat_IsGodStixEntry(titleId);
}
