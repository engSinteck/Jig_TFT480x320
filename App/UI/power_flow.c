/**
 * power_flow.c  -  animated energy-flow arrows engine (LVGL 9.5)
 *
 * One transparent lv_obj per path (sized to its bounding box); arrows are
 * drawn as A8 images recolored in LV_EVENT_DRAW_MAIN. Each chase step
 * invalidates only the straight runs of arrows (thin strips), so the
 * cost per step is tiny even on SPI displays.
 */
#include "power_flow.h"

#define PF_TICK_MS        50      /* shared timer resolution      */
#define PF_DEF_PERIOD_MS  500     /* default chase step           */
#define PF_DEF_OPA_LIT    LV_OPA_COVER
#define PF_DEF_OPA_DIM    64      /* 25 % - measured on the art   */
#define PF_CHASE_LEN      3       /* 1 lit every 3 arrows         */

static const uint8_t s_flip[4] = { PF_ARROW_LEFT, PF_ARROW_RIGHT, PF_ARROW_DOWN, PF_ARROW_UP };

typedef struct pf_ctx {
    lv_obj_t             * obj;
    struct pf_ctx        * next;
    const pf_arrow_set_t * set;
    const pf_arrow_t     * arrows;
    uint8_t                n;
    int16_t                x0, y0;      /* bbox origin in parent coords */
    pf_state_t             state;
    uint8_t                phase;
    uint16_t               period_ms;
    uint16_t               acc_ms;
    lv_color_t             color;
    lv_opa_t               opa_lit;
    lv_opa_t               opa_dim;
} pf_ctx_t;

static pf_ctx_t   * s_head  = NULL;
static lv_timer_t * s_timer = NULL;
static uint32_t     s_last  = 0;

static inline pf_ctx_t * pf_get(lv_obj_t * flow)
{
    return flow ? (pf_ctx_t *)lv_obj_get_user_data(flow) : NULL;
}

static void pf_arrow_area(const pf_ctx_t * c, const lv_area_t * oc, uint8_t i, lv_area_t * a)
{
    /* box size of the table direction (a flipped arrow has the same size) */
    const lv_image_dsc_t * img = c->set->img[c->arrows[i].dir];
    a->x1 = oc->x1 + (c->arrows[i].x - c->x0);
    a->y1 = oc->y1 + (c->arrows[i].y - c->y0);
    a->x2 = a->x1 + img->header.w - 1;
    a->y2 = a->y1 + img->header.h - 1;
}

/* Invalidate each straight run of arrows instead of the whole bbox */
static void pf_invalidate_runs(pf_ctx_t * c)
{
    lv_area_t oc, run, a;
    lv_obj_get_coords(c->obj, &oc);

    pf_arrow_area(c, &oc, 0, &run);
    for(uint8_t i = 1; i < c->n; i++) {
        pf_arrow_area(c, &oc, i, &a);
        if(c->arrows[i].dir == c->arrows[i - 1].dir) {
            if(a.x1 < run.x1) run.x1 = a.x1;
            if(a.y1 < run.y1) run.y1 = a.y1;
            if(a.x2 > run.x2) run.x2 = a.x2;
            if(a.y2 > run.y2) run.y2 = a.y2;
        }
        else {
            lv_obj_invalidate_area(c->obj, &run);
            run = a;
        }
    }
    lv_obj_invalidate_area(c->obj, &run);
}

static void pf_timer_cb(lv_timer_t * t)
{
    LV_UNUSED(t);
    uint32_t el = lv_tick_elaps(s_last);
    s_last = lv_tick_get();
    if(el > 1000) el = 1000;

    for(pf_ctx_t * c = s_head; c; c = c->next) {
        if(c->state != PF_STATE_FWD && c->state != PF_STATE_REV) continue;
        c->acc_ms += (uint16_t)el;
        if(c->acc_ms < c->period_ms) continue;
        c->acc_ms = (c->acc_ms >= 2 * c->period_ms) ? 0 : (uint16_t)(c->acc_ms - c->period_ms);
        c->phase  = (uint8_t)((c->phase + 1) % PF_CHASE_LEN);
        pf_invalidate_runs(c);
    }
}

static void pf_draw_cb(lv_event_t * e)
{
    pf_ctx_t   * c     = (pf_ctx_t *)lv_event_get_user_data(e);
    lv_layer_t * layer = lv_event_get_layer(e);
    if(c->state == PF_STATE_OFF) return;

    lv_area_t oc;
    lv_obj_get_coords(c->obj, &oc);

    lv_draw_image_dsc_t d;
    lv_draw_image_dsc_init(&d);
    d.recolor     = c->color;          /* A8 images take their color from recolor */
    d.recolor_opa = LV_OPA_COVER;

    const bool rev = (c->state == PF_STATE_REV);
    const bool run = (c->state == PF_STATE_FWD) || rev;

    for(uint8_t i = 0; i < c->n; i++) {
        uint8_t k   = rev ? (uint8_t)(c->n - 1 - i) : i;
        uint8_t dir = rev ? s_flip[c->arrows[i].dir] : c->arrows[i].dir;
        bool    lit = run && ((k % PF_CHASE_LEN) == c->phase);

        lv_area_t a;
        pf_arrow_area(c, &oc, i, &a);
        d.src = c->set->img[dir];
        d.opa = lit ? c->opa_lit : c->opa_dim;
        lv_draw_image(layer, &d, &a);
    }
}

static void pf_delete_cb(lv_event_t * e)
{
    pf_ctx_t * c = (pf_ctx_t *)lv_event_get_user_data(e);

    pf_ctx_t ** pp = &s_head;
    while(*pp && *pp != c) pp = &(*pp)->next;
    if(*pp) *pp = c->next;
    lv_free(c);

    if(s_head == NULL && s_timer) {
        lv_timer_delete(s_timer);
        s_timer = NULL;
    }
}

/* ------------------------------------------------------------------ */

lv_obj_t * power_flow_create(lv_obj_t * parent, const pf_arrow_set_t * set,
                             const pf_arrow_t * arrows, uint8_t n)
{
    if(set == NULL || arrows == NULL || n == 0) return NULL;

    pf_ctx_t * c = (pf_ctx_t *)lv_malloc_zeroed(sizeof(pf_ctx_t));
    LV_ASSERT_MALLOC(c);
    if(c == NULL) return NULL;

    int16_t x1 = INT16_MAX, y1 = INT16_MAX, x2 = INT16_MIN, y2 = INT16_MIN;
    for(uint8_t i = 0; i < n; i++) {
        const lv_image_dsc_t * img = set->img[arrows[i].dir];
        if(arrows[i].x < x1) x1 = arrows[i].x;
        if(arrows[i].y < y1) y1 = arrows[i].y;
        if(arrows[i].x + (int16_t)img->header.w > x2) x2 = arrows[i].x + (int16_t)img->header.w;
        if(arrows[i].y + (int16_t)img->header.h > y2) y2 = arrows[i].y + (int16_t)img->header.h;
    }

    c->set       = set;
    c->arrows    = arrows;
    c->n         = n;
    c->x0        = x1;
    c->y0        = y1;
    c->state     = PF_STATE_IDLE;
    c->period_ms = PF_DEF_PERIOD_MS;
    c->color     = lv_color_white();
    c->opa_lit   = PF_DEF_OPA_LIT;
    c->opa_dim   = PF_DEF_OPA_DIM;

    c->obj = lv_obj_create(parent);
    lv_obj_remove_style_all(c->obj);
    lv_obj_remove_flag(c->obj, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(c->obj, x1, y1);
    lv_obj_set_size(c->obj, x2 - x1, y2 - y1);
    lv_obj_set_user_data(c->obj, c);
    lv_obj_add_event_cb(c->obj, pf_draw_cb,   LV_EVENT_DRAW_MAIN, c);
    lv_obj_add_event_cb(c->obj, pf_delete_cb, LV_EVENT_DELETE,    c);

    c->next = s_head;
    s_head  = c;

    if(s_timer == NULL) {
        s_last  = lv_tick_get();
        s_timer = lv_timer_create(pf_timer_cb, PF_TICK_MS, NULL);
    }
    return c->obj;
}

void power_flow_screen_create(lv_obj_t * parent, const pf_screen_desc_t * desc,
                              lv_obj_t ** out_flows)
{
    for(uint8_t i = 0; i < desc->n_paths; i++) {
        lv_obj_t * f = power_flow_create(parent, desc->set,
                                         desc->paths[i].arrows, desc->paths[i].n);
        if(out_flows) out_flows[i] = f;
    }
}

void power_flow_set_state(lv_obj_t * flow, pf_state_t st)
{
    pf_ctx_t * c = pf_get(flow);
    if(c == NULL || c->state == st) return;
    c->state  = st;
    c->acc_ms = 0;
    lv_obj_invalidate(flow);
}

void power_flow_set_period(lv_obj_t * flow, uint16_t step_ms)
{
    pf_ctx_t * c = pf_get(flow);
    if(c) c->period_ms = (step_ms < PF_TICK_MS) ? PF_TICK_MS : step_ms;
}

void power_flow_set_color(lv_obj_t * flow, lv_color_t color)
{
    pf_ctx_t * c = pf_get(flow);
    if(c == NULL) return;
    c->color = color;
    lv_obj_invalidate(flow);
}

void power_flow_set_opa(lv_obj_t * flow, lv_opa_t lit, lv_opa_t dim)
{
    pf_ctx_t * c = pf_get(flow);
    if(c == NULL) return;
    c->opa_lit = lit;
    c->opa_dim = dim;
    lv_obj_invalidate(flow);
}

void power_flow_set_power(lv_obj_t * flow, int32_t watts, int32_t deadband_w,
                          int32_t max_w, uint16_t slow_ms, uint16_t fast_ms,
                          pf_state_t idle_state)
{
    int32_t aw = (watts < 0) ? -watts : watts;
    if(aw < deadband_w) {
        power_flow_set_state(flow, idle_state);
        return;
    }
    if(aw > max_w) aw = max_w;
    int32_t span = (max_w > deadband_w) ? (max_w - deadband_w) : 1;
    int32_t ms   = slow_ms - ((int32_t)(slow_ms - fast_ms) * (aw - deadband_w)) / span;

    power_flow_set_period(flow, (uint16_t)ms);
    power_flow_set_state(flow, (watts > 0) ? PF_STATE_FWD : PF_STATE_REV);
}

void power_flow_screen_set_state(lv_obj_t * flow, pf_state_t st)
{
    power_flow_set_state(flow, st);
}
