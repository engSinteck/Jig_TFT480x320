/**
 * power_flow_screens.h - geometry of each Sinteck inverter screen
 * (arrow shape + paths extracted pixel-by-pixel from the artwork)
 */
#ifndef POWER_FLOW_SCREENS_H
#define POWER_FLOW_SCREENS_H

#include "power_flow.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---------- INVERTER_1 (main screen, arrow 10x9) ---------- */
typedef enum {
    PF1_GRID_LOAD = 0,  /* utility -> load (bypass, top row)                 */
    PF1_GRID_INV,       /* utility -> inverter                               */
    PF1_INV_LOAD,       /* inverter -> load                                  */
    PF1_PV_INV,         /* AUX-PV -> inverter                                */
    PF1_BAT_INV,        /* battery -> inverter (FWD = discharge, REV = charge) */
    PF1_COUNT
} pf_inv1_flow_t;

extern const pf_screen_desc_t pf_screen_inverter1;

/* ---------- INVERTER_A (house screen, arrow 12x10) ---------- */
typedef enum {
    PFA_GRID_LOAD = 0,  /* utility -> by pass -> load (left column)          */
    PFA_GRID_INV,       /* utility -> inverter                               */
    PFA_INV_LOAD,       /* inverter -> load (right column)                   */
    PFA_INV_BAT,        /* inverter -> battery (charge, 3 arrows)            */
    PFA_PV_INV,         /* AUX.PV -> inverter (long left column)             */
    PFA_BAT_INV,        /* battery -> inverter (discharge, bottom)           */
    PFA_COUNT
} pf_inva_flow_t;

extern const pf_screen_desc_t pf_screen_inverter_a;

#ifdef __cplusplus
}
#endif

#endif /* POWER_FLOW_SCREENS_H */
