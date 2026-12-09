/*
 * screen_inverter.c - Tela de fluxo de energia do inversor iXCEED (480x320, LVGL 9.5)
 *
 *   +--------------------------------------------------------------+
 *   |  iXCEED 6.5K     Rede          27/11/26 08:52      41C  (o)  |  barra superior
 *   +-----------------+                          +-----------------+
 *   |  SOLAR   (arco) |---.                  .---| REDE    (arco)  |
 *   |      0.00 kW    |   |      ( HUB )     |   |      3.17 kW    |
 *   +-----------------+   '---  modo/temp ---'   +-----------------+
 *   | BATERIA (arco)  |   .---              ---. | CARGA   (arco)  |
 *   |  -1.95 kW  13%  |---'                    '-|      0.50 kW    |
 *   +-----------------+                          +-----------------+
 *
 * Pontos animados correm pelas linhas no sentido do fluxo de potencia.
 * Dados: inv_get_snapshot() (inv_port_stm32h5).
 *
 * Fontes: usa Montserrat 24 para os valores se LV_FONT_MONTSERRAT_24 = 1 no lv_conf.h
 * (recomendado); senao cai para a 16.
 */
#include "screen_inverter.h"
#include "../src/inv_port_stm32h5.h"
#include "screen_inv_config.h"
#include <stdio.h>
#include <math.h>

LV_IMG_DECLARE(INVERTER);

/* ------------------------------------------------------------- aparencia */
#define C_BG        lv_color_hex(0x0D1117)
#define C_CARD      lv_color_hex(0x161B22)
#define C_BORDER    lv_color_hex(0x2A313C)
#define C_TEXT      lv_color_hex(0xE6EDF3)
#define C_MUTED     lv_color_hex(0x8B949E)
#define C_TRACK     lv_color_hex(0x262C36)
#define C_PV        lv_color_hex(0xF2B705)
#define C_GRID      lv_color_hex(0x3FA7FF)
#define C_BAT       lv_color_hex(0x3DDC84)
#define C_LOAD      lv_color_hex(0xB48CFF)
#define C_OK        lv_color_hex(0x3DDC84)
#define C_WARN      lv_color_hex(0xFFA94D)
#define C_FAIL      lv_color_hex(0xFF5C5C)

#if LV_FONT_MONTSERRAT_24
#define FONT_VALUE  (&lv_font_montserrat_24)
#else
#define FONT_VALUE  (&lv_font_montserrat_16)
#endif
#define FONT_TITLE  (&lv_font_montserrat_14)
#define FONT_SMALL  (&lv_font_montserrat_14)

/* fundos de escala dos arcos (W) */
#define SCALE_PV_W    7200
#define SCALE_GRID_W  6500
#define SCALE_LOAD_W  6500
#define SCALE_BAT_W   5500

#define FLOW_MIN_W    20      /* abaixo disso nao anima */
#define TOPBAR_H      30

/* ---------------------------------------------------------------- geometria */
#define CARD_W   150
#define CARD_H   126
#define CARD_X_L 6
#define CARD_X_R (480 - 6 - CARD_W)
#define CARD_Y_T (TOPBAR_H + 6)
#define CARD_Y_B (320 - 6 - CARD_H)
#define HUB_D    92
#define HUB_CX   240
#define HUB_CY   ((CARD_Y_T + CARD_Y_B + CARD_H) / 2)

typedef enum { N_PV = 0, N_GRID, N_BAT, N_LOAD, N_COUNT } node_id_t;

typedef struct {
    lv_obj_t      *card, *arc, *title, *value, *unit, *sub;
    lv_obj_t      *line, *dot;
    lv_point_precise_t pts[3];
    lv_anim_t      anim;
    int8_t         dir;      /* +1 no sentido no->hub, -1 hub->no, 0 parado */
    lv_color_t     color;
} node_t;

lv_obj_t *Tela_Inversor;
lv_obj_t *img_fundo_inverter;

static node_t     s_n[N_COUNT];
static lv_obj_t  *s_hub, *s_hub_mode, *s_hub_temp;
static lv_obj_t  *s_lbl_model, *s_lbl_status, *s_lbl_clock, *s_led;
static lv_timer_t *s_timer;

/* ---------------------------------------------------------- ponto animado */
static void path_pos(const node_t *n, int32_t p, int32_t *x, int32_t *y)
{
    /* p: 0..1000 ao longo da polilinha de 3 pontos (no -> hub) */
    const lv_point_precise_t *a = n->pts;
    int32_t l1 = LV_ABS((int32_t)(a[1].x - a[0].x)) + LV_ABS((int32_t)(a[1].y - a[0].y));
    int32_t l2 = LV_ABS((int32_t)(a[2].x - a[1].x)) + LV_ABS((int32_t)(a[2].y - a[1].y));
    int32_t d  = (int32_t)(((int64_t)(l1 + l2) * p) / 1000);
    if (d <= l1) {
        *x = (int32_t)a[0].x + (int32_t)((a[1].x - a[0].x) * d / (l1 ? l1 : 1));
        *y = (int32_t)a[0].y + (int32_t)((a[1].y - a[0].y) * d / (l1 ? l1 : 1));
    } else {
        d -= l1;
        *x = (int32_t)a[1].x + (int32_t)((a[2].x - a[1].x) * d / (l2 ? l2 : 1));
        *y = (int32_t)a[1].y + (int32_t)((a[2].y - a[1].y) * d / (l2 ? l2 : 1));
    }
}

static void dot_exec(void *var, int32_t v)
{
    node_t *n = (node_t *)var;
    int32_t x, y;
    path_pos(n, n->dir >= 0 ? v : 1000 - v, &x, &y);
    lv_obj_set_pos(n->dot, x - 4, y - 4);
}

static void set_flow(node_t *n, int8_t dir)
{
    if (dir == n->dir) return;
    n->dir = dir;
    lv_anim_delete(n, dot_exec);
    if (dir == 0) {
        lv_obj_add_flag(n->dot, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_line_opa(n->line, LV_OPA_40, 0);
        return;
    }
    lv_obj_remove_flag(n->dot, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_line_opa(n->line, LV_OPA_COVER, 0);
    lv_anim_init(&n->anim);
    lv_anim_set_var(&n->anim, n);
    lv_anim_set_exec_cb(&n->anim, dot_exec);
    lv_anim_set_values(&n->anim, 0, 1000);
    lv_anim_set_duration(&n->anim, 1400);
    lv_anim_set_repeat_count(&n->anim, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&n->anim);
}

/* ---------------------------------------------------------------- criacao */
static lv_obj_t *mk_label(lv_obj_t *parent, const lv_font_t *f, lv_color_t c, const char *txt)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, c, 0);
    lv_label_set_text(l, txt);
    return l;
}

static void mk_node(node_id_t id, int32_t x, int32_t y, const char *title, lv_color_t color,
                    bool right_side, bool bottom)
{
    node_t *n = &s_n[id];
    n->color = color;

    /* cartao */
    n->card = lv_obj_create(Tela_Inversor);
    lv_obj_remove_flag(n->card, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(n->card, x, y);
    lv_obj_set_size(n->card, CARD_W, CARD_H);
    lv_obj_set_style_bg_color(n->card, C_CARD, 0);
    lv_obj_set_style_border_color(n->card, C_BORDER, 0);
    lv_obj_set_style_border_width(n->card, 1, 0);
    lv_obj_set_style_radius(n->card, 10, 0);
    lv_obj_set_style_pad_all(n->card, 0, 0);

    /* faixa colorida lateral, do lado do hub */
    lv_obj_t *strip = lv_obj_create(n->card);
    lv_obj_remove_flag(strip, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(strip, 4, CARD_H - 24);
    lv_obj_align(strip, right_side ? LV_ALIGN_LEFT_MID : LV_ALIGN_RIGHT_MID, right_side ? 3 : -3, 0);
    lv_obj_set_style_bg_color(strip, color, 0);
    lv_obj_set_style_border_width(strip, 0, 0);
    lv_obj_set_style_radius(strip, 2, 0);

    /* arco 270 graus, abrindo para baixo */
    n->arc = lv_arc_create(n->card);
    lv_obj_remove_flag(n->arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(n->arc, 92, 92);
    lv_obj_align(n->arc, LV_ALIGN_TOP_MID, 0, 18);
    lv_arc_set_bg_angles(n->arc, 135, 45);
    lv_arc_set_range(n->arc, 0, 1000);
    lv_arc_set_value(n->arc, 0);
    lv_obj_set_style_arc_width(n->arc, 8, LV_PART_MAIN);
    lv_obj_set_style_arc_width(n->arc, 8, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(n->arc, C_TRACK, LV_PART_MAIN);
    lv_obj_set_style_arc_color(n->arc, color, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(n->arc, true, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(n->arc, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_pad_all(n->arc, 0, LV_PART_KNOB);

    n->title = mk_label(n->card, FONT_TITLE, C_MUTED, title);
    lv_obj_align(n->title, LV_ALIGN_TOP_MID, 0, 3);

    n->value = mk_label(n->card, FONT_VALUE, C_TEXT, "--");
    lv_obj_align(n->value, LV_ALIGN_TOP_MID, 0, 48);
    n->unit = mk_label(n->card, FONT_SMALL, C_MUTED, "kW");
    lv_obj_align_to(n->unit, n->value, LV_ALIGN_OUT_BOTTOM_MID, 0, 0);

    n->sub = mk_label(n->card, FONT_SMALL, color, "");
    lv_obj_set_width(n->sub, CARD_W - 12);
    lv_obj_set_style_text_align(n->sub, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(n->sub, LV_ALIGN_BOTTOM_MID, 0, -6);

    /* linha em L: borda do cartao -> hub */
    int32_t ex = right_side ? x : x + CARD_W;            /* borda interna */
    int32_t ey = y + CARD_H / 2;
    int32_t kx = right_side ? HUB_CX + 40 : HUB_CX - 40; /* joelho */
    int32_t dy = 22;                                     /* toca o circulo do hub */
    int32_t hy = bottom ? HUB_CY + dy : HUB_CY - dy;
    n->pts[0].x = ex; n->pts[0].y = ey;
    n->pts[1].x = kx; n->pts[1].y = ey;
    n->pts[2].x = kx; n->pts[2].y = hy;

    n->line = lv_line_create(Tela_Inversor);
    lv_line_set_points(n->line, n->pts, 3);
    lv_obj_set_style_line_width(n->line, 2, 0);
    lv_obj_set_style_line_color(n->line, color, 0);
    lv_obj_set_style_line_opa(n->line, LV_OPA_40, 0);
    lv_obj_set_style_line_rounded(n->line, true, 0);

    n->dot = lv_obj_create(Tela_Inversor);
    lv_obj_remove_flag(n->dot, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(n->dot, 8, 8);
    lv_obj_set_style_radius(n->dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(n->dot, color, 0);
    lv_obj_set_style_border_width(n->dot, 0, 0);
    lv_obj_set_style_shadow_width(n->dot, 8, 0);
    lv_obj_set_style_shadow_color(n->dot, color, 0);
    lv_obj_add_flag(n->dot, LV_OBJ_FLAG_HIDDEN);
    n->dir = 0;
}

static void ev_gear(lv_event_t *e) { (void)e; screen_inv_config_show(); }

static void mk_topbar(void)
{
    lv_obj_t *bar = lv_obj_create(Tela_Inversor);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, 480, TOPBAR_H);
    lv_obj_set_style_bg_color(bar, C_CARD, 0);
    lv_obj_set_style_border_width(bar, 0, 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_radius(bar, 0, 0);
    lv_obj_set_style_pad_hor(bar, 8, 0);
    lv_obj_set_style_pad_ver(bar, 0, 0);

    s_lbl_model = mk_label(bar, FONT_SMALL, C_TEXT, "Inversor");
    lv_obj_align(s_lbl_model, LV_ALIGN_LEFT_MID, 0, 0);

    s_lbl_status = mk_label(bar, FONT_SMALL, C_MUTED, "Conectando...");
    lv_label_set_long_mode(s_lbl_status, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(s_lbl_status, 160);
    lv_obj_align_to(s_lbl_status, s_lbl_model, LV_ALIGN_OUT_RIGHT_MID, 12, 0);

    s_led = lv_obj_create(bar);
    lv_obj_remove_flag(s_led, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(s_led, 10, 10);
    lv_obj_set_style_radius(s_led, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(s_led, 0, 0);
    lv_obj_set_style_bg_color(s_led, C_FAIL, 0);
    lv_obj_align(s_led, LV_ALIGN_RIGHT_MID, -42, 0);

    s_lbl_clock = mk_label(bar, FONT_SMALL, C_MUTED, "--/--/-- --:--");
    lv_obj_align(s_lbl_clock, LV_ALIGN_RIGHT_MID, -60, 0);

    /* botao de configuracao: area de toque maior que o icone */
    lv_obj_t *gear = lv_button_create(bar);
    lv_obj_set_size(gear, 38, 26);
    lv_obj_align(gear, LV_ALIGN_RIGHT_MID, 4, 0);
    lv_obj_set_style_bg_color(gear, C_BORDER, 0);
    lv_obj_set_style_bg_color(gear, C_GRID, LV_STATE_PRESSED);
    lv_obj_set_style_radius(gear, 6, 0);
    lv_obj_set_style_shadow_width(gear, 0, 0);
    lv_obj_set_ext_click_area(gear, 6);
    lv_obj_t *gl = mk_label(gear, FONT_SMALL, C_TEXT, LV_SYMBOL_SETTINGS);
    lv_obj_center(gl);
    lv_obj_add_event_cb(gear, ev_gear, LV_EVENT_CLICKED, NULL);
}

static void mk_hub(void)
{
    s_hub = lv_obj_create(Tela_Inversor);
    lv_obj_remove_flag(s_hub, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(s_hub, HUB_D, HUB_D);
    lv_obj_set_pos(s_hub, HUB_CX - HUB_D / 2, HUB_CY - HUB_D / 2);
    lv_obj_set_style_radius(s_hub, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(s_hub, C_CARD, 0);
    lv_obj_set_style_border_width(s_hub, 3, 0);
    lv_obj_set_style_border_color(s_hub, C_MUTED, 0);
    lv_obj_set_style_pad_all(s_hub, 0, 0);

    s_hub_mode = mk_label(s_hub, FONT_SMALL, C_TEXT, "---");
    lv_obj_align(s_hub_mode, LV_ALIGN_CENTER, 0, -10);
    s_hub_temp = mk_label(s_hub, FONT_SMALL, C_MUTED, "-- C");
    lv_obj_align(s_hub_temp, LV_ALIGN_CENTER, 0, 12);
}

/* ------------------------------------------------------------- atualizacao */
static void set_arc(node_t *n, int32_t w, int32_t scale)
{
    int32_t v = (int32_t)(LV_ABS(w) * 1000 / scale);
    lv_arc_set_value(n->arc, v > 1000 ? 1000 : v);
}

static void set_kw(node_t *n, int32_t w)
{
    lv_label_set_text_fmt(n->value, "%s%d.%02d", w < 0 ? "-" : "",
                          (int)(LV_ABS(w) / 1000), (int)((LV_ABS(w) % 1000) / 10));
    lv_obj_align(n->value, LV_ALIGN_TOP_MID, 0, 48);
    lv_obj_align_to(n->unit, n->value, LV_ALIGN_OUT_BOTTOM_MID, 0, 0);
}

static void update_cb(lv_timer_t *t)
{
    (void)t;
    inv_snapshot_t s;
    inv_get_snapshot(&s);
    char b[48];

    /* barra superior */
    lv_obj_set_style_bg_color(s_led, s.online ? C_OK : C_FAIL, 0);
    if (s.id_valid) {
        lv_label_set_text(s_lbl_model, s.id.model);
        lv_obj_align_to(s_lbl_status, s_lbl_model, LV_ALIGN_OUT_RIGHT_MID, 12, 0);
    }
    if (s.rtc_valid)
        lv_label_set_text_fmt(s_lbl_clock, "%02u/%02u/%02u %02u:%02u",
                              s.rtc.dd, s.rtc.mo, s.rtc.yy, s.rtc.hh, s.rtc.mi);

    if (!s.online) {
        lv_label_set_text(s_lbl_status, "Sem comunicacao");
        lv_obj_set_style_text_color(s_lbl_status, C_FAIL, 0);
        lv_label_set_text(s_hub_mode, "OFFLINE");
        lv_obj_set_style_border_color(s_hub, C_FAIL, 0);
        lv_label_set_text(s_hub_temp, "");
        for (int i = 0; i < N_COUNT; i++) {          /* sem dados velhos na tela */
            set_flow(&s_n[i], 0);
            lv_label_set_text(s_n[i].value, "--");
            lv_obj_align(s_n[i].value, LV_ALIGN_TOP_MID, 0, 48);
            lv_obj_align_to(s_n[i].unit, s_n[i].value, LV_ALIGN_OUT_BOTTOM_MID, 0, 0);
            lv_label_set_text(s_n[i].sub, "");
            lv_arc_set_value(s_n[i].arc, 0);
        }
        return;
    }
    const inv_realtime_t *r = &s.rt;

    /* potencias (W). Rede nao vem pronta: estimada pelo balanco
     * PV + rede + descarga = carga + carga_bat  (perdas ignoradas) */
    int32_t pv_w   = (int32_t)r->pv1_w + (int32_t)r->pv2_w;
    int32_t load_w = (int32_t)r->load_w + (int32_t)r->load2_w;
    int32_t bat_w  = (int32_t)lroundf(r->bat_v * (r->bat_chg_a - r->bat_dis_a)); /* + carregando */
    bool    grid_ok = r->grid_v > 90.0f;
    int32_t grid_w = grid_ok ? load_w + bat_w - pv_w : 0;
    if (grid_w < 0) grid_w = 0;                    /* sem medicao de exportacao */

    /* modo */
    const char *mode; lv_color_t mc;
    if (r->fault_code) { mode = "FALHA"; mc = C_FAIL; }
    else if (r->inv_v > 50.0f) { mode = "BATERIA"; mc = C_WARN; }
    else if (grid_ok) { mode = "REDE"; mc = C_OK; }
    else { mode = "STANDBY"; mc = C_MUTED; }
    lv_label_set_text(s_hub_mode, mode);
    lv_obj_set_style_border_color(s_hub, mc, 0);
    lv_label_set_text_fmt(s_hub_temp, "%d C", r->temp_c);

    if (r->fault_code) {
        lv_label_set_text_fmt(s_lbl_status, "Falha %u: %s", r->fault_code,
                              inv_fault_str((uint8_t)r->fault_code));
        lv_obj_set_style_text_color(s_lbl_status, C_FAIL, 0);
    } else {
        lv_label_set_text_fmt(s_lbl_status, "Carga %u%%", r->load_pct);
        lv_obj_set_style_text_color(s_lbl_status, C_MUTED, 0);
    }

    /* SOLAR */
    set_kw(&s_n[N_PV], pv_w);
    set_arc(&s_n[N_PV], pv_w, SCALE_PV_W);
    snprintf(b, sizeof b, "%.0f V  %.1f A", (double)r->pv1_v, (double)(r->pv1_a + r->pv2_a));
    lv_label_set_text(s_n[N_PV].sub, b);
    set_flow(&s_n[N_PV], pv_w > FLOW_MIN_W ? +1 : 0);

    /* REDE */
    set_kw(&s_n[N_GRID], grid_w);
    set_arc(&s_n[N_GRID], grid_w, SCALE_GRID_W);
    if (grid_ok) snprintf(b, sizeof b, "%.0f V  %.1f Hz", (double)r->grid_v, (double)r->grid_hz);
    else         snprintf(b, sizeof b, "Sem rede");
    lv_label_set_text(s_n[N_GRID].sub, b);
    set_flow(&s_n[N_GRID], grid_w > FLOW_MIN_W ? +1 : 0);

    /* BATERIA: arco = SOC */
    set_kw(&s_n[N_BAT], bat_w);                    /* + carregando, - descarregando */
    lv_arc_set_value(s_n[N_BAT].arc, r->soc * 10);
    lv_obj_set_style_arc_color(s_n[N_BAT].arc,
        r->soc < 20 ? C_FAIL : (r->soc < 40 ? C_WARN : C_BAT), LV_PART_INDICATOR);
    snprintf(b, sizeof b, "%u%%  %.1f V", r->soc, (double)r->bat_v);
    lv_label_set_text_fmt(s_n[N_BAT].title, "%s BATERIA",
        r->soc >= 90 ? LV_SYMBOL_BATTERY_FULL : r->soc >= 65 ? LV_SYMBOL_BATTERY_3 :
        r->soc >= 40 ? LV_SYMBOL_BATTERY_2 : r->soc >= 15 ? LV_SYMBOL_BATTERY_1 : LV_SYMBOL_BATTERY_EMPTY);
    lv_label_set_text(s_n[N_BAT].sub, b);
    set_flow(&s_n[N_BAT], bat_w < -FLOW_MIN_W ? +1 : (bat_w > FLOW_MIN_W ? -1 : 0));

    /* CARGA */
    set_kw(&s_n[N_LOAD], load_w);
    set_arc(&s_n[N_LOAD], load_w, SCALE_LOAD_W);
    float out_v = r->inv_v > 50.0f ? r->inv_v : r->grid1_v;   /* bateria: tensao do inversor */
    snprintf(b, sizeof b, "%.0f V  %.1f A", (double)out_v, (double)(r->load_a + r->load2_a));
    lv_label_set_text(s_n[N_LOAD].sub, b);
    set_flow(&s_n[N_LOAD], load_w > FLOW_MIN_W ? -1 : 0);
}

/* ------------------------------------------------------------------- API */
void screen_inverter(void)
{
/*
	Tela_Inversor = lv_obj_create(NULL);
    lv_obj_remove_flag(Tela_Inversor, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(Tela_Inversor, C_BG, 0);
    lv_obj_set_style_bg_opa(Tela_Inversor, LV_OPA_COVER, 0);

    mk_topbar();
    mk_node(N_PV,   CARD_X_L, CARD_Y_T, "SOLAR",                   C_PV,   false, false);
    mk_node(N_GRID, CARD_X_R, CARD_Y_T, "REDE",                    C_GRID, true,  false);
    mk_node(N_BAT,  CARD_X_L, CARD_Y_B, LV_SYMBOL_BATTERY_3 " BATERIA", C_BAT,  false, true);
    mk_node(N_LOAD, CARD_X_R, CARD_Y_B, LV_SYMBOL_HOME " CARGA",   C_LOAD, true,  true);
    mk_hub();

    // pontos por cima das linhas e do hub
    for (int i = 0; i < N_COUNT; i++) lv_obj_move_foreground(s_n[i].dot);

    s_timer = lv_timer_create(update_cb, 1000, NULL);
    update_cb(s_timer);
*/
    Tela_Inversor = lv_obj_create(NULL);
	lv_obj_clear_flag(Tela_Inversor, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
	lv_obj_set_style_bg_color(Tela_Inversor, lv_color_hex(0x000000), 0);
	lv_obj_set_style_bg_grad_color(Tela_Inversor, lv_color_hex(0x000000), 0);

	// Imagem de Fundo
	img_fundo_inverter = lv_img_create(Tela_Inversor);
	//lv_img_set_src(img_fundo_inverter, &INVERTER);
	lv_img_set_src(img_fundo_inverter, "S:/INVERTER_R.bin");
	lv_obj_set_pos(img_fundo_inverter, 0, 0);
}

void screen_inverter_show(void)
{
    if (!Tela_Inversor) screen_inverter();
    lv_screen_load_anim(Tela_Inversor, LV_SCR_LOAD_ANIM_FADE_IN, 200, 0, false);
}
