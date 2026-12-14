/**
 * power_flow.c  -  animated energy-flow arrows (LVGL 9.5, 480x320)
 *
 * Arrow masks and coordinates were extracted pixel-by-pixel from INVERTER_1.
 * Coordinates are LCD pixels (top-left of each arrow box).
 *
 * Rendering: one transparent lv_obj per flow (sized to its bounding box),
 * arrows drawn as A8 images recolored in LV_EVENT_DRAW_MAIN.
 * Each step invalidates only the straight runs of arrows (8-10 px tall
 * strips), so the cost per step is tiny even on SPI.
 */
#include "power_flow.h"

#define PF_TICK_MS        50      /* shared timer resolution            */
#define PF_DEF_PERIOD_MS  500     /* default chase step                 */
#define PF_DEF_OPA_LIT    LV_OPA_COVER
#define PF_DEF_OPA_DIM    64      /* 25 % - measured on the figure      */
#define PF_CHASE_LEN      3       /* 1 lit every 3 arrows               */

/* ------------------------------------------------------------------ */
/*  Arrow masks (A8) and INVERTER_1 path tables - generated            */
/* ------------------------------------------------------------------ */
static const uint8_t pf_arrow_right_map[90] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x3E, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0xE6, 0x6C, 0x00, 0x00, 0x00,
    0x60, 0x97, 0x97, 0x97, 0x97, 0xF7, 0xFF, 0x8B, 0x00, 0x00,
    0xA1, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xAB, 0x00,
    0xA1, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x85,
    0xA1, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x9E, 0x00,
    0x58, 0x8B, 0x8B, 0x8B, 0x8A, 0xF6, 0xFF, 0x80, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0xE4, 0x60, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x00, 0x00, 0x00, 0x00
};

static const uint8_t pf_arrow_left_map[90] = {
    0x00, 0x00, 0x00, 0x00, 0x3E, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x6C, 0xE6, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x8B, 0xFF, 0xF7, 0x97, 0x97, 0x97, 0x97, 0x60,
    0x00, 0xAB, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xA1,
    0x85, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xA1,
    0x00, 0x9E, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xA1,
    0x00, 0x00, 0x80, 0xFF, 0xF6, 0x8A, 0x8B, 0x8B, 0x8B, 0x58,
    0x00, 0x00, 0x00, 0x60, 0xE4, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x36, 0x00, 0x00, 0x00, 0x00, 0x00
};

static const uint8_t pf_arrow_up_map[90] = {
    0x00, 0x00, 0x00, 0x00, 0x85, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0xAB, 0xFF, 0x9E, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x8B, 0xFF, 0xFF, 0xFF, 0x80, 0x00, 0x00,
    0x00, 0x6C, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x60, 0x00,
    0x3E, 0xE6, 0xF7, 0xFF, 0xFF, 0xFF, 0xF6, 0xE4, 0x36,
    0x00, 0x00, 0x97, 0xFF, 0xFF, 0xFF, 0x8A, 0x00, 0x00,
    0x00, 0x00, 0x97, 0xFF, 0xFF, 0xFF, 0x8B, 0x00, 0x00,
    0x00, 0x00, 0x97, 0xFF, 0xFF, 0xFF, 0x8B, 0x00, 0x00,
    0x00, 0x00, 0x97, 0xFF, 0xFF, 0xFF, 0x8B, 0x00, 0x00,
    0x00, 0x00, 0x60, 0xA1, 0xA1, 0xA1, 0x58, 0x00, 0x00
};

static const uint8_t pf_arrow_down_map[90] = {
    0x00, 0x00, 0x58, 0xA1, 0xA1, 0xA1, 0x60, 0x00, 0x00,
    0x00, 0x00, 0x8B, 0xFF, 0xFF, 0xFF, 0x97, 0x00, 0x00,
    0x00, 0x00, 0x8B, 0xFF, 0xFF, 0xFF, 0x97, 0x00, 0x00,
    0x00, 0x00, 0x8B, 0xFF, 0xFF, 0xFF, 0x97, 0x00, 0x00,
    0x00, 0x00, 0x8A, 0xFF, 0xFF, 0xFF, 0x97, 0x00, 0x00,
    0x36, 0xE4, 0xF6, 0xFF, 0xFF, 0xFF, 0xF7, 0xE6, 0x3E,
    0x00, 0x60, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x6C, 0x00,
    0x00, 0x00, 0x80, 0xFF, 0xFF, 0xFF, 0x8B, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x9E, 0xFF, 0xAB, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x85, 0x00, 0x00, 0x00, 0x00
};

static const pf_arrow_t pf_path_grid_load[] = {
    { 39,  94, PF_ARROW_UP},
    { 48,  88, PF_ARROW_RIGHT},
    { 60,  88, PF_ARROW_RIGHT},
    { 72,  88, PF_ARROW_RIGHT},
    { 83,  88, PF_ARROW_RIGHT},
    { 95,  88, PF_ARROW_RIGHT},
    {107,  88, PF_ARROW_RIGHT},
    {119,  88, PF_ARROW_RIGHT},
    {131,  88, PF_ARROW_RIGHT},
    {143,  88, PF_ARROW_RIGHT},
    {154,  88, PF_ARROW_RIGHT},
    {166,  88, PF_ARROW_RIGHT},
    {178,  88, PF_ARROW_RIGHT},
    {190,  88, PF_ARROW_RIGHT},
    {202,  88, PF_ARROW_RIGHT},
    {213,  88, PF_ARROW_RIGHT},
    {223,  94, PF_ARROW_DOWN},
};

static const pf_arrow_t pf_path_grid_inv[] = {
    { 67, 134, PF_ARROW_RIGHT},
    { 79, 134, PF_ARROW_RIGHT},
    { 91, 134, PF_ARROW_RIGHT},
};

static const pf_arrow_t pf_path_inv_load[] = {
    {165, 134, PF_ARROW_RIGHT},
    {177, 134, PF_ARROW_RIGHT},
    {189, 134, PF_ARROW_RIGHT},
};

static const pf_arrow_t pf_path_pv_inv[] = {
    { 48, 180, PF_ARROW_RIGHT},
    { 60, 180, PF_ARROW_RIGHT},
    { 71, 180, PF_ARROW_RIGHT},
    { 82, 174, PF_ARROW_UP},
    { 82, 162, PF_ARROW_UP},
    { 91, 155, PF_ARROW_RIGHT},
};

static const pf_arrow_t pf_path_bat_inv[] = {
    {287, 151, PF_ARROW_DOWN},
    {287, 163, PF_ARROW_DOWN},
    {287, 175, PF_ARROW_DOWN},
    {276, 180, PF_ARROW_LEFT},
    {264, 180, PF_ARROW_LEFT},
    {252, 180, PF_ARROW_LEFT},
    {241, 180, PF_ARROW_LEFT},
    {229, 180, PF_ARROW_LEFT},
    {217, 180, PF_ARROW_LEFT},
    {205, 180, PF_ARROW_LEFT},
    {193, 180, PF_ARROW_LEFT},
    {181, 180, PF_ARROW_LEFT},
    {170, 180, PF_ARROW_LEFT},
    {158, 180, PF_ARROW_LEFT},
    {149, 174, PF_ARROW_UP},
};

#define PF_IMG(map_, w_, h_)                                   \
    { .header = { .magic  = LV_IMAGE_HEADER_MAGIC,             \
                  .cf     = LV_COLOR_FORMAT_A8,                \
                  .flags  = 0,                                 \
                  .w      = (w_),                              \
                  .h      = (h_),                              \
                  .stride = (w_) },                            \
      .data_size = sizeof(map_),                               \
      .data      = (map_) }

/* index = pf_arrow_dir_t */
static const lv_image_dsc_t s_arrow_img[4] = {
    PF_IMG(pf_arrow_right_map, 10, 9),
    PF_IMG(pf_arrow_left_map,  10, 9),
    PF_IMG(pf_arrow_up_map,     9, 10),
    PF_IMG(pf_arrow_down_map,   9, 10),
};

static const uint8_t s_flip[4] = { PF_ARROW_LEFT, PF_ARROW_RIGHT, PF_ARROW_DOWN, PF_ARROW_UP };

/* ------------------------------------------------------------------ */

typedef struct pf_ctx {
    lv_obj_t         * obj;
    struct pf_ctx    * next;
    const pf_arrow_t * arrows;
    uint8_t            n;
    int16_t            x0, y0;      /* bbox origin in parent coords */
    pf_state_t         state;
    uint8_t            phase;       /* 0..PF_CHASE_LEN-1 */
    uint16_t           period_ms;
    uint16_t           acc_ms;
    lv_color_t         color;
    lv_opa_t           opa_lit;
    lv_opa_t           opa_dim;
} pf_ctx_t;

static pf_ctx_t   * s_head  = NULL;
static lv_timer_t * s_timer = NULL;
static uint32_t     s_last  = 0;
static lv_obj_t   * s_flows[PF_FLOW_COUNT];

static inline pf_ctx_t * pf_get(lv_obj_t * flow)
{
    return flow ? (pf_ctx_t *)lv_obj_get_user_data(flow) : NULL;
}

static inline uint8_t pf_dir_of(const pf_ctx_t * c, uint8_t i)
{
    uint8_t d = c->arrows[i].dir;
    return (c->state == PF_STATE_REV) ? s_flip[d] : d;
}

static void pf_arrow_area(const pf_ctx_t * c, const lv_area_t * oc, uint8_t i, lv_area_t * a)
{
    const lv_image_dsc_t * img = &s_arrow_img[c->arrows[i].dir];  /* same size when flipped */
    a->x1 = oc->x1 + (c->arrows[i].x - c->x0);
    a->y1 = oc->y1 + (c->arrows[i].y - c->y0);
    a->x2 = a->x1 + img->header.w - 1;
    a->y2 = a->y1 + img->header.h - 1;
}

/* Invalidate each straight run of arrows (few small strips instead of the bbox) */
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
    d.recolor     = c->color;      /* A8 images take their color from recolor */
    d.recolor_opa = LV_OPA_COVER;

    const bool run = (c->state == PF_STATE_FWD || c->state == PF_STATE_REV);

    for(uint8_t i = 0; i < c->n; i++) {
        uint8_t k = (c->state == PF_STATE_REV) ? (uint8_t)(c->n - 1 - i) : i;
        bool lit  = run && ((k % PF_CHASE_LEN) == c->phase);

        lv_area_t a;
        pf_arrow_area(c, &oc, i, &a);
        d.src = &s_arrow_img[pf_dir_of(c, i)];
        d.opa = lit ? c->opa_lit : c->opa_dim;
        lv_draw_image(layer, &d, &a);
    }
}

static void pf_delete_cb(lv_event_t * e)
{
    pf_ctx_t * c = (pf_ctx_t *)lv_event_get_user_data(e);

    for(int i = 0; i < PF_FLOW_COUNT; i++) if(s_flows[i] == c->obj) s_flows[i] = NULL;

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
/*  Generic API                                                        */
/* ------------------------------------------------------------------ */

lv_obj_t * power_flow_create(lv_obj_t * parent, const pf_arrow_t * arrows, uint8_t n)
{
    if(arrows == NULL || n == 0) return NULL;

    pf_ctx_t * c = (pf_ctx_t *)lv_malloc_zeroed(sizeof(pf_ctx_t));
    LV_ASSERT_MALLOC(c);
    if(c == NULL) return NULL;

    /* bounding box of all arrows */
    int16_t x1 = INT16_MAX, y1 = INT16_MAX, x2 = INT16_MIN, y2 = INT16_MIN;
    for(uint8_t i = 0; i < n; i++) {
        const lv_image_dsc_t * img = &s_arrow_img[arrows[i].dir];
        if(arrows[i].x < x1) x1 = arrows[i].x;
        if(arrows[i].y < y1) y1 = arrows[i].y;
        if(arrows[i].x + (int16_t)img->header.w > x2) x2 = arrows[i].x + (int16_t)img->header.w;
        if(arrows[i].y + (int16_t)img->header.h > y2) y2 = arrows[i].y + (int16_t)img->header.h;
    }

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
    if(c) c->period_ms = step_ms < PF_TICK_MS ? PF_TICK_MS : step_ms;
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
                          int32_t max_w, uint16_t slow_ms, uint16_t fast_ms)
{
    int32_t aw = (watts < 0) ? -watts : watts;
    if(aw < deadband_w) {
        power_flow_set_state(flow, PF_STATE_IDLE);
        return;
    }
    if(aw > max_w) aw = max_w;
    int32_t span = (max_w > deadband_w) ? (max_w - deadband_w) : 1;
    int32_t ms   = slow_ms - ((int32_t)(slow_ms - fast_ms) * (aw - deadband_w)) / span;

    power_flow_set_period(flow, (uint16_t)ms);
    power_flow_set_state(flow, (watts > 0) ? PF_STATE_FWD : PF_STATE_REV);
}

/* ------------------------------------------------------------------ */
/*  INVERTER_1 screen                                                  */
/* ------------------------------------------------------------------ */

void power_flow_screen_init(lv_obj_t * parent)
{
    s_flows[PF_FLOW_GRID_LOAD] = power_flow_create(parent, pf_path_grid_load,
                                    (uint8_t)(sizeof(pf_path_grid_load) / sizeof(pf_arrow_t)));
    s_flows[PF_FLOW_GRID_INV]  = power_flow_create(parent, pf_path_grid_inv,
                                    (uint8_t)(sizeof(pf_path_grid_inv) / sizeof(pf_arrow_t)));
    s_flows[PF_FLOW_INV_LOAD]  = power_flow_create(parent, pf_path_inv_load,
                                    (uint8_t)(sizeof(pf_path_inv_load) / sizeof(pf_arrow_t)));
    s_flows[PF_FLOW_PV_INV]    = power_flow_create(parent, pf_path_pv_inv,
                                    (uint8_t)(sizeof(pf_path_pv_inv) / sizeof(pf_arrow_t)));
    s_flows[PF_FLOW_BAT_INV]   = power_flow_create(parent, pf_path_bat_inv,
                                    (uint8_t)(sizeof(pf_path_bat_inv) / sizeof(pf_arrow_t)));
}

lv_obj_t * power_flow_get(pf_flow_id_t id)
{
    return (id < PF_FLOW_COUNT) ? s_flows[id] : NULL;
}

void power_flow_screen_set_state(pf_flow_id_t id, pf_state_t st)
{
    power_flow_set_state(power_flow_get(id), st);
}
