#pragma once

// El contador generico "draws" no prueba que el panel haya llegado al display.
// Solo estas senales de ensure/scan-out confirman que el HUD pinto o encontro
// el panel en la superficie que se esta escaneando.
static inline int HudVisibilityPolicy_Confirmed(
    unsigned int before_pres_yes, unsigned int before_pres_no,
    unsigned int before_ens_draws, unsigned int before_scan_agree,
    unsigned int after_pres_yes, unsigned int after_pres_no,
    unsigned int after_ens_draws, unsigned int after_scan_agree) {
    return (after_pres_yes > before_pres_yes) ||
           (after_pres_no > before_pres_no) ||
           (after_ens_draws > before_ens_draws) ||
           (after_scan_agree > before_scan_agree);
}
