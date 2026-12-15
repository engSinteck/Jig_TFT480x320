/**
 * power_flow.h  -  Sinteck inverter screens: animated energy-flow arrows
 * LVGL 9.5 / 480x320
 *
 * Generic engine: fixed arrows (A8 masks), "chase" animation
 * (1 lit of every 3, others dim 25%), lit position steps along the path.
 *
 * The screen geometry (arrow shape + paths) lives in power_flow_screens.c
 * as a pf_screen_desc_t, so the same engine drives INVERTER_1, INVERTER_A, ...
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

/** One arrow: top-left of its box in PARENT coords + direction (FWD state) */
typedef struct {
    int16_t x;
    int16_t y;
    uint8_t dir;                         /* pf_arrow_dir_t */
} pf_arrow_t;

/** Arrow shape for one screen: A8 images indexed by pf_arrow_dir_t */
typedef struct {
    const lv_image_dsc_t * img[4];
} pf_arrow_set_t;

/** One path = ordered list of arrows (flow order in FWD state) */
typedef struct {
    const pf_arrow_t * arrows;
    uint8_t            n;
} pf_path_t;

/** Complete screen geometry */
typedef struct {
    const pf_arrow_set_t * set;
    const pf_path_t      * paths;
    uint8_t                n_paths;
} pf_screen_desc_t;

typedef enum {
    PF_STATE_OFF = 0,   /* nothing drawn                         */
    PF_STATE_IDLE,      /* all arrows dim, static                */
    PF_STATE_FWD,       /* chase in table order                  */
    PF_STATE_REV,       /* arrows flipped, chase in reverse      */
} pf_state_t;

/* ---- screen helper ---- */

/**
 * Create every path of a screen descriptor.
 * parent must be at (0,0) without padding (e.g. the screen itself).
 * Call AFTER creating the background image so the arrows are on top.
 * out_flows[i] receives the handle of desc->paths[i] (array of desc->n_paths).
 */
void power_flow_screen_create(lv_obj_t * parent, const pf_screen_desc_t * desc,
                              lv_obj_t ** out_flows);

/* ---- per-flow API ---- */

lv_obj_t * power_flow_create(lv_obj_t * parent, const pf_arrow_set_t * set,
                             const pf_arrow_t * arrows, uint8_t n);
void power_flow_set_state(lv_obj_t * flow, pf_state_t st);
void power_flow_set_period(lv_obj_t * flow, uint16_t step_ms);        /* default 250 ms */
void power_flow_set_color(lv_obj_t * flow, lv_color_t color);         /* default white  */
void power_flow_set_opa(lv_obj_t * flow, lv_opa_t lit, lv_opa_t dim); /* 255 / 64       */

/**
 * Drive a flow from a power reading:
 *   |watts| <  deadband -> idle_state (PF_STATE_IDLE = dim, or PF_STATE_OFF)
 *   watts   >= deadband -> FWD,  watts <= -deadband -> REV
 *   step period goes from slow_ms (at deadband) to fast_ms (at max_w).
 */
void power_flow_set_power(lv_obj_t * flow, int32_t watts, int32_t deadband_w,
                          int32_t max_w, uint16_t slow_ms, uint16_t fast_ms,
                          pf_state_t idle_state);

void power_flow_screen_set_state(lv_obj_t * flow, pf_state_t st);

#ifdef __cplusplus
}
#endif

#endif /* POWER_FLOW_H */
