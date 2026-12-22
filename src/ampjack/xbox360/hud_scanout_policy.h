#pragma once

// El scan-out se direcciona para el GPU con el mismo alias de 0xE0000000 que
// usan los fetch normales. Solo se permite un scan-out alineado y con pitch
// igual al del fetch valido de g_pic; si no coincide, el HUD verde se queda en
// su fallback nativo en vez de escribir en una superficie incompatible.
static inline unsigned int HudScanoutPolicy_GpuBase(unsigned int scan_phys,
                                                     unsigned int fb_pitch,
                                                     unsigned int scan_pitch) {
    if (scan_phys < 0x1000u || scan_phys >= 0x20000000u || (scan_phys & 0xfffu))
        return 0u;
    if (fb_pitch == 0u || scan_pitch != fb_pitch)
        return 0u;
    return 0xE0000000u + scan_phys;
}
