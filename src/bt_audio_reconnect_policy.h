#pragma once

// Seleccion round-robin de dispositivos de audio Bluetooth guardados para el
// auto-reconnect. Antes solo se paginaba lastDeviceAddress; si ese altavoz o
// auricular estaba apagado, los demas nunca se intentaban. cursor -1 busca
// desde el indice 0.
static inline int BtAudioReconnectPolicy_NextIndex(const bool* eligible, int count, int cursor) {
    if (!eligible || count <= 0) return -1;
    int c = cursor;
    if (c < -1 || c >= count) c = -1;
    for (int step = 1; step <= count; ++step) {
        int idx = (c + step) % count;
        if (idx < 0) idx += count;
        if (eligible[idx]) return idx;
    }
    return -1;
}
