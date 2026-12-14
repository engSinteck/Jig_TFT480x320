/**
 * power_flow.h  -  Sinteck inverter screen: animated energy-flow arrows
 * LVGL 9.5 / 480x320
 *
 * Faithful to the INVERTER_1 layout:
 *  - fixed solid arrows (shaft + head), 10x9 px, A8 mask extracted from the art
 *  - "chase" animation: 1 of every 3 arrows lit (white 100%), others dim (25%)
 *  - lit position steps along the path direction
 *
 * The background image must NOT contain the arrows: they are drawn here.
 */
#ifndef POWER_FLOW_H
#define POWER_FLOW_H

#include "lvgl.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PF_ARROW_RIGHT = 0,
    PF_ARROW_LEFT,
    PF_ARROW_UP,
    PF_ARROW_DOWN,
} pf_arrow_dir_t;

/** One arrow: top-left of its box in PARENT coords + direction (in FWD state) */
typedef struct {
    int16_t x;
    int16_t y;
    uint8_t dir;            /* pf_arrow_dir_t */
} pf_arrow_t;

typedef enum {
    PF_STATE_OFF = 0,       /* nothing drawn                                  */
    PF_STATE_IDLE,          /* all arrows dim, static (as GRID->INV in figure) */
    PF_STATE_FWD,           /* chase in table order                           */
    PF_STATE_REV,           /* arrows flipped, chase in reverse order         */
} pf_state_t;

/* Flows of the INVERTER_1 screen */
typedef enum {
    PF_FLOW_GRID_LOAD = 0,  /* utility -> load (bypass, top row)        */
    PF_FLOW_GRID_INV,       /* utility -> inverter (middle-left)        */
    PF_FLOW_INV_LOAD,       /* inverter -> load (middle-right)          */
    PF_FLOW_PV_INV,         /* AUX-PV -> inverter (bottom-left)         */
    PF_FLOW_BAT_INV,        /* battery -> inverter (FWD = discharging)  */
    PF_FLOW_COUNT
} pf_flow_id_t;

/* ---- screen-level API (uses the built-in INVERTER_1 tables) ---- */

/** Create all flows. parent must be at (0,0) with no padding (e.g. the screen).
 *  Call AFTER creating the background image so arrows are on top. */
void       power_flow_screen_init(lv_obj_t * parent);
lv_obj_t * power_flow_get(pf_flow_id_t id);
void       power_flow_screen_set_state(pf_flow_id_t id, pf_state_t st);

/* ---- generic API (any arrow list) ---- */

lv_obj_t * power_flow_create(lv_obj_t * parent, const pf_arrow_t * arrows, uint8_t n);
void       power_flow_set_state(lv_obj_t * flow, pf_state_t st);
void       power_flow_set_period(lv_obj_t * flow, uint16_t step_ms);   /* default 250 ms */
void       power_flow_set_color(lv_obj_t * flow, lv_color_t color);    /* default white  */
void       power_flow_set_opa(lv_obj_t * flow, lv_opa_t lit, lv_opa_t dim); /* 255 / 64 */

/**
 * Drive from a power reading:
 *   |watts| <  deadband -> IDLE (dim)
 *   watts   >= deadband -> FWD,  watts <= -deadband -> REV
 *   step period goes from slow_ms (at deadband) to fast_ms (at max_w).
 *   Pass slow_ms == fast_ms for a fixed speed.
 */
void power_flow_set_power(lv_obj_t * flow, int32_t watts, int32_t deadband_w,
                          int32_t max_w, uint16_t slow_ms, uint16_t fast_ms);

#ifdef __cplusplus
}
#endif

#endif /* POWER_FLOW_H */
