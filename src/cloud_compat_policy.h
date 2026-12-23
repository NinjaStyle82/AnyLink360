#pragma once

// Títulos de GodStix: la tienda (0x05AB81F0) y el juego en la nube que lanza
// (0xFFFF011D). Se pausa desde la tienda porque el fallo puede ocurrir en la
// transición al cloud antes de que llegue a registrarse el título del juego.
// Ethernet, Bluetooth, HID y mapeo de mandos siguen funcionando.
static inline bool CloudCompat_IsGodStixCloudTitle(unsigned int titleId) {
    return titleId == 0x05AB81F0u || titleId == 0xFFFF011Du;
}
