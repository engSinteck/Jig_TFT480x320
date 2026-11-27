/*
 * screen_inv_config.c - Teste dos comandos de configuracao do inversor (LVGL 9.5, 480x320)
 *
 *   +--------------------------------------------------------------+
 *   | < Voltar     Configuracao do inversor (teste)            (o) |
 *   +-------------------+------------------------------------------+
 *   | 10h Rede alta des |  Bateria: alta, desliga        0x14      |
 *   | 11h Rede alta ret |  Faixa 55,0 - 59,0 V   Atual 57,6 V      |
 *   | ...               |   [ - ]      57,6 V      [ + ]           |
 *   | 14h Bat alta desl |   [ Gravar ]             [ Reler ]       |
 *   | ...  (rolagem)    |  Resultado: OK - lido 57,6 V             |
 *   +-------------------+------------------------------------------+
 *
 * Toda escrita pede confirmacao. A gravacao e feita pela tarefa do inversor
 * (inv_set_param_async), que rele a configuracao e publica o resultado.
 */
#include "screen_inv_config.h"
#include "screen_inverter.h"
#include "../src/inv_port_stm32h5.h"
#include <stdio.h>
#include <string.h>

/* ------------------------------------------------------------- aparencia */
#define C_BG      lv_color_hex(0x0D1117)
#define C_CARD    lv_color_hex(0x161B22)
#define C_BORDER  lv_color_hex(0x2A313C)
#define C_TEXT    lv_color_hex(0xE6EDF3)
#define C_MUTED   lv_color_hex(0x8B949E)
#define C_ACCENT  lv_color_hex(0x3FA7FF)
#define C_OK      lv_color_hex(0x3DDC84)
#define C_WARN    lv_color_hex(0xFFA94D)
#define C_FAIL    lv_color_hex(0xFF5C5C)

#if LV_FONT_MONTSERRAT_24
#define FONT_BIG  (&lv_font_montserrat_24)
#else
#define FONT_BIG  (&lv_font_montserrat_16)
#endif
#define FONT_MID  (&lv_font_montserrat_16)
#define FONT_SM   (&lv_font_montserrat_14)

/* ------------------------------------------------------ tabela de parametros */
typedef struct { uint16_t v; const char *txt; } opt_t;

typedef enum { K_NUM, K_ENUM, K_SOC2_H, K_SOC2_L } kind_t;
typedef enum { R_NONE, R_GRID, R_BAT } range_by_t;   /* faixa depende do sistema */

typedef struct {
    uint8_t      no;          /* numero do parametro (Tabela 1) */
    const char  *name;
    kind_t       kind;
    uint8_t      div;         /* 10 -> 0,1 unidade */
    const char  *unit;
    range_by_t   rby;
    uint16_t     min[2], max[2];   /* [0]=230 V/48 V  [1]=115 V/24 V */
    uint16_t     step;
    const opt_t *opts;
    uint8_t      nopts;
    bool         danger;      /* muda o comportamento do equipamento */
} pdef_t;

static const opt_t o_power[] = {
    {0,"1 kW"},{1,"1,5 kW"},{2,"2 kW"},{3,"3 kW"},{4,"3,5 kW"},{5,"4 kW"},{6,"4,2 kW"},{7,"5 kW"},
    {8,"5,5 kW"},{9,"6,5 kW"},{10,"6,2 kW"},{11,"8,2 kW"},{12,"10,2 kW"},{13,"11 kW"},{14,"12 kW"}};
static const opt_t o_mode[]   = {{1,"Prioridade PV"},{2,"PV + bateria"},{3,"Prioridade rede"}};
static const opt_t o_acv[]    = {{0,"110 V"},{1,"115 V"},{2,"120 V"},{3,"220 V"},{4,"230 V"},{5,"240 V"}};
static const opt_t o_freq[]   = {{50,"50 Hz"},{60,"60 Hz"}};
static const opt_t o_btype[]  = {{1,"LiFePO4"},{2,"Chumbo-acido"},{3,"Litio NMC"},{4,"Sodio-ion"}};
static const opt_t o_bvolt[]  = {{0,"12 V"},{1,"24 V"},{2,"48 V"},{3,"96 V"}};
static const opt_t o_socl[]   = {{0xAA,"Alta"},{0x55,"Baixa"}};
static const opt_t o_wake[]   = {{0x55,"Habilitado"},{0xAA,"Desabilitado"}};
static const opt_t o_onoff[]  = {{0x55,"Ligado"},{0xAA,"Desligado"}};
static const opt_t o_buzz[]   = {{0xFF,"Habilitado"},{0x00,"Desabilitado"}};
static const opt_t o_ongrid[] = {{0x55,"Injeta na rede"},{0xAA,"Sem injecao"},{0xAB,"Sem injecao, TC"},
                                 {0xAC,"Sem injecao, medidor"},{0x54,"Off-grid puro"}};
static const opt_t o_onoff01[]= {{0,"Desabilitado"},{1,"Habilitado"}};
static const opt_t o_aa00[]   = {{0xAA,"Habilitado"},{0x00,"Desabilitado"}};

#define E(a) a, (uint8_t)(sizeof(a) / sizeof(a[0]))
static const pdef_t P[] = {
 {0x00,"Potencia nominal",        K_ENUM,1,"",R_NONE,{0},{0},1,E(o_power),  true },
 {0x01,"Modo de trabalho",        K_ENUM,1,"",R_NONE,{0},{0},1,E(o_mode),   false},
 {0x02,"Tensao da rede",          K_ENUM,1,"",R_NONE,{0},{0},1,E(o_acv),    true },
 {0x03,"Frequencia da rede",      K_ENUM,1,"",R_NONE,{0},{0},1,E(o_freq),   true },
 {0x04,"Tipo de bateria",         K_ENUM,1,"",R_NONE,{0},{0},1,E(o_btype),  true },
 {0x05,"Tensao da bateria",       K_ENUM,1,"",R_NONE,{0},{0},1,E(o_bvolt),  true },
 {0x06,"Reserva de carga",        K_ENUM,1,"",R_NONE,{0},{0},1,E(o_socl),   false},
 {0x07,"Despertar bateria",       K_ENUM,1,"",R_NONE,{0},{0},1,E(o_wake),   false},
 {0x08,"Liga/desliga remoto",     K_ENUM,1,"",R_NONE,{0},{0},1,E(o_onoff),  true },
 {0x09,"Buzzer",                  K_ENUM,1,"",R_NONE,{0},{0},1,E(o_buzz),   false},
 {0x0A,"Injecao na rede",         K_ENUM,1,"",R_NONE,{0},{0},1,E(o_ongrid), true },
 {0x0B,"Protecao por SOC",        K_NUM, 1,"%",R_NONE,{0,0},{20,20},1,NULL,0,false},
 {0x0C,"Tarifa ponta/fora-ponta", K_ENUM,1,"",R_NONE,{0},{0},1,E(o_onoff01),false},
 {0x0D,"Operacao em paralelo",    K_ENUM,1,"",R_NONE,{0},{0},1,E(o_aa00),   true },
 {0x0E,"Endereco CAN paralelo",   K_NUM, 1,"",R_NONE,{1,1},{16,16},1,NULL,0,true},
 {0x0F,"Gerador diesel",          K_ENUM,1,"",R_NONE,{0},{0},1,E(o_aa00),   false},
 {0x10,"Rede alta: desliga",      K_NUM,10,"V",R_GRID,{2550,1400},{2850,1650},10,NULL,0,false},
 {0x11,"Rede alta: retorno",      K_NUM,10,"V",R_GRID,{2480,1350},{2780,1600},10,NULL,0,false},
 {0x12,"Rede baixa: retorno",     K_NUM,10,"V",R_GRID,{1650, 850},{2000,1000},10,NULL,0,false},
 {0x13,"Rede baixa: desliga",     K_NUM,10,"V",R_GRID,{1580, 800},{1900, 950},10,NULL,0,false},
 {0x14,"Bateria alta: desliga",   K_NUM,10,"V",R_BAT, { 550, 275},{ 590, 295}, 1,NULL,0,false},
 {0x15,"Bateria alta: retorno",   K_NUM,10,"V",R_BAT, { 540, 270},{ 580, 290}, 1,NULL,0,false},
 {0x16,"Bateria baixa: retorno",  K_NUM,10,"V",R_BAT, { 430, 215},{ 510, 255}, 1,NULL,0,false},
 {0x17,"Bateria baixa: desliga",  K_NUM,10,"V",R_BAT, { 410, 205},{ 500, 250}, 1,NULL,0,false},
 {0x18,"Alarme bateria alta",     K_NUM,10,"V",R_BAT, { 550, 275},{ 580, 290}, 1,NULL,0,false},
 {0x19,"Alarme bateria baixa",    K_NUM,10,"V",R_BAT, { 440, 220},{ 510, 255}, 1,NULL,0,false},
 {0x1A,"Corrente max. carga",     K_NUM,10,"A",R_NONE,{ 300, 300},{1000,1000},10,NULL,0,false},
 {0x1B,"Corrente max. descarga",  K_NUM,10,"A",R_NONE,{ 500, 500},{1500,1500},10,NULL,0,false},
 {0x1C,"2a saida: SOC religa",    K_SOC2_H,1,"%",R_NONE,{20,20},{50,50},1,NULL,0,false},
 {0x1C,"2a saida: SOC corte",     K_SOC2_L,1,"%",R_NONE,{ 0, 0},{40,40},1,NULL,0,false},
};
#define NP ((int)(sizeof(P) / sizeof(P[0])))

/* ------------------------------------------------------------------ estado */
lv_obj_t *Tela_InvConfig;
static lv_obj_t *s_list, *s_rows[NP];
static lv_obj_t *s_name, *s_info, *s_cur, *s_val, *s_minus, *s_plus, *s_dd;
static lv_obj_t *s_btn_wr, *s_btn_rd, *s_res, *s_led, *s_warn;
static int       s_sel = -1;
static uint16_t  s_edit;          /* valor em edicao (cru, sem escala) */
static uint32_t  s_last_seq;
static lv_timer_t *s_tmr;

/* -------------------------------------------------------------- utilidades */
static uint8_t ridx(const pdef_t *d, const inv_snapshot_t *s)
{
    if (!s->cfg_valid) return 0;
    if (d->rby == R_GRID) return s->cfg.ac_volt_type <= 2 ? 1 : 0;   /* 110/115/120 V */
    if (d->rby == R_BAT)  return s->cfg.bat_volt_type == 1 ? 1 : 0;  /* 24 V */
    return 0;
}

static void fmt_val(const pdef_t *d, uint16_t raw, char *b, size_t n)
{
    if (d->kind == K_ENUM) {
        for (int i = 0; i < d->nopts; i++)
            if (d->opts[i].v == raw) { snprintf(b, n, "%s", d->opts[i].txt); return; }
        snprintf(b, n, "0x%02X ?", raw);
    } else if (d->div == 10) {
        snprintf(b, n, "%u,%u %s", raw / 10u, raw % 10u, d->unit);
    } else {
        snprintf(b, n, "%u %s", raw, d->unit);
    }
}

/* valor do parametro (para K_SOC2_* so o byte correspondente) */
static uint16_t cur_value(const pdef_t *d, const inv_snapshot_t *s)
{
    uint16_t w = inv_cfg_get(&s->cfg, d->no);
    if (d->kind == K_SOC2_H) return w >> 8;
    if (d->kind == K_SOC2_L) return w & 0xFF;
    return w;
}

/* palavra a gravar (0x1C leva os dois bytes) */
static uint16_t word_to_write(const pdef_t *d, const inv_snapshot_t *s)
{
    uint16_t w = inv_cfg_get(&s->cfg, d->no);
    if (d->kind == K_SOC2_H) return (uint16_t)((s_edit << 8) | (w & 0xFF));
    if (d->kind == K_SOC2_L) return (uint16_t)((w & 0xFF00) | (s_edit & 0xFF));
    return s_edit;
}

/* validacao extra alem da faixa */
static const char *validate(const pdef_t *d, const inv_snapshot_t *s)
{
    if (d->no == 0x0B && s_edit >= 1 && s_edit <= 4) return "Use 0 (desliga) ou 5-20 %";
    if (d->kind == K_SOC2_L) {
        uint16_t h = inv_cfg_get(&s->cfg, 0x1C) >> 8;
        if (s_edit + 10u > h) return "Corte deve ficar 10 pontos abaixo do religa";
    }
    if (d->kind == K_SOC2_H) {
        uint16_t l = inv_cfg_get(&s->cfg, 0x1C) & 0xFF;
        if (l + 10u > s_edit) return "Religa deve ficar 10 pontos acima do corte";
    }
    return NULL;
}

/* -------------------------------------------------------------- painel direito */
static void show_edit(void)
{
    if (s_sel < 0) return;
    const pdef_t *d = &P[s_sel];
    char b[40];
    if (d->kind == K_ENUM) {
        for (int i = 0; i < d->nopts; i++)
            if (d->opts[i].v == s_edit) { lv_dropdown_set_selected(s_dd, (uint32_t)i); break; }
    } else {
        fmt_val(d, s_edit, b, sizeof b);
        lv_label_set_text(s_val, b);
    }
}

static void refresh_static(const inv_snapshot_t *s)
{
    const pdef_t *d = &P[s_sel];
    char b[96], v1[24], v2[24];
    lv_label_set_text(s_name, d->name);
    lv_obj_set_style_text_color(s_name, d->danger ? C_WARN : C_TEXT, 0);
    if (d->kind == K_ENUM) {
        snprintf(b, sizeof b, "Parametro 0x%02X", d->no);
    } else {
        uint8_t r = ridx(d, s);
        pdef_t nu = *d; nu.unit = "";               /* minimo sem unidade */
        fmt_val(&nu, d->min[r], v1, sizeof v1);
        fmt_val(d, d->max[r], v2, sizeof v2);
        snprintf(b, sizeof b, "Faixa %sa %s   (0x%02X)", v1, v2, d->no);
    }
    lv_label_set_text(s_info, b);

    bool en = d->kind == K_ENUM;
    if (en) {
        char opts[256] = "";
        for (int i = 0; i < d->nopts; i++) {
            strncat(opts, d->opts[i].txt, sizeof opts - strlen(opts) - 2);
            if (i < d->nopts - 1) strcat(opts, "\n");
        }
        lv_dropdown_set_options(s_dd, opts);
    }
    lv_obj_set_flag(s_dd, LV_OBJ_FLAG_HIDDEN, !en);
    lv_obj_set_flag(s_val, LV_OBJ_FLAG_HIDDEN, en);
    lv_obj_set_flag(s_minus, LV_OBJ_FLAG_HIDDEN, en);
    lv_obj_set_flag(s_plus, LV_OBJ_FLAG_HIDDEN, en);
}

static void select_param(int i)
{
    inv_snapshot_t s;
    inv_get_snapshot(&s);
    if (s_sel >= 0) lv_obj_remove_state(s_rows[s_sel], LV_STATE_CHECKED);
    s_sel = i;
    lv_obj_add_state(s_rows[i], LV_STATE_CHECKED);
    lv_obj_scroll_to_view(s_rows[i], LV_ANIM_ON);

    const pdef_t *d = &P[i];
    if (s.cfg_valid) s_edit = cur_value(d, &s);
    else s_edit = d->kind == K_ENUM ? d->opts[0].v : d->min[0];
    refresh_static(&s);
    show_edit();
}

/* ----------------------------------------------------------------- eventos */
static void ev_row(lv_event_t *e)   { select_param((int)(intptr_t)lv_event_get_user_data(e)); }

static void ev_step(lv_event_t *e)
{
    if (s_sel < 0) return;
    inv_snapshot_t s;
    inv_get_snapshot(&s);
    const pdef_t *d = &P[s_sel];
    uint8_t r = ridx(d, &s);
    int32_t dir = (int32_t)(intptr_t)lv_event_get_user_data(e);
    int32_t v = (int32_t)s_edit + dir * d->step;
    if (v < d->min[r]) v = d->min[r];
    if (v > d->max[r]) v = d->max[r];
    s_edit = (uint16_t)v;
    show_edit();
}

static void ev_dd(lv_event_t *e)
{
    (void)e;
    if (s_sel < 0) return;
    s_edit = P[s_sel].opts[lv_dropdown_get_selected(s_dd)].v;
}

static void ev_reload(lv_event_t *e)
{
    (void)e;
    inv_request_config_reload();
    lv_label_set_text(s_res, "Relendo configuracao...");
    lv_obj_set_style_text_color(s_res, C_MUTED, 0);
}

static void ev_confirm(lv_event_t *e)
{
    lv_obj_t *mb = (lv_obj_t *)lv_event_get_user_data(e);
    inv_snapshot_t s;
    inv_get_snapshot(&s);
    const pdef_t *d = &P[s_sel];
    uint16_t w = word_to_write(d, &s);
    if (!inv_set_param_async(d->no, w)) {
        lv_label_set_text(s_res, "Escrita anterior ainda em andamento");
        lv_obj_set_style_text_color(s_res, C_WARN, 0);
    }
    lv_msgbox_close_async(mb);   /* fechar dentro do evento do proprio botao: async */
}

static void ev_cancel(lv_event_t *e) { lv_msgbox_close_async((lv_obj_t *)lv_event_get_user_data(e)); }

static void ev_write(lv_event_t *e)
{
    (void)e;
    if (s_sel < 0) return;
    inv_snapshot_t s;
    inv_get_snapshot(&s);
    const pdef_t *d = &P[s_sel];

    const char *err = validate(d, &s);
    if (err) {
        lv_label_set_text(s_res, err);
        lv_obj_set_style_text_color(s_res, C_FAIL, 0);
        return;
    }
    char from[24], to[24], txt[160];
    fmt_val(d, cur_value(d, &s), from, sizeof from);
    fmt_val(d, s_edit, to, sizeof to);
    snprintf(txt, sizeof txt, "%s\n%s  ->  %s%s", d->name, from, to,
             d->danger ? "\n\nATENCAO: altera o funcionamento do inversor." : "");

    lv_obj_t *mb = lv_msgbox_create(NULL);
    lv_obj_t *tl = lv_msgbox_add_title(mb, "Gravar no inversor?");
    lv_obj_set_style_text_color(tl, C_TEXT, 0);
    lv_msgbox_add_text(mb, txt);
    lv_obj_t *bc = lv_msgbox_add_footer_button(mb, "Cancelar");
    lv_obj_t *bo = lv_msgbox_add_footer_button(mb, "Gravar");
    lv_obj_set_style_bg_color(bo, d->danger ? C_FAIL : C_ACCENT, 0);
    lv_obj_add_event_cb(bc, ev_cancel,  LV_EVENT_CLICKED, mb);
    lv_obj_add_event_cb(bo, ev_confirm, LV_EVENT_CLICKED, mb);
    lv_obj_set_width(mb, 340);
    lv_obj_set_style_bg_color(mb, C_CARD, 0);
    lv_obj_set_style_border_color(mb, d->danger ? C_FAIL : C_BORDER, 0);
    lv_obj_set_style_border_width(mb, 2, 0);
    lv_obj_set_style_text_color(mb, C_TEXT, 0);
    lv_obj_set_style_bg_color(lv_msgbox_get_header(mb), C_BORDER, 0);
    lv_obj_set_style_bg_color(lv_msgbox_get_footer(mb), C_CARD, 0);
    lv_obj_set_style_bg_color(bc, C_BORDER, 0);
    lv_obj_center(mb);
}

static void ev_back(lv_event_t *e) { (void)e; screen_inverter_show(); }

/* ---------------------------------------------------------------- timer */
static void tmr_cb(lv_timer_t *t)
{
    (void)t;
    if (lv_screen_active() != Tela_InvConfig) return;
    inv_snapshot_t s;
    inv_get_snapshot(&s);
    char b[96], v1[24], v2[24];

    lv_obj_set_style_bg_color(s_led, s.online ? C_OK : C_FAIL, 0);

    if (s_sel >= 0) {
        const pdef_t *d = &P[s_sel];
        if (s.cfg_valid) {
            fmt_val(d, cur_value(d, &s), v1, sizeof v1);
            lv_label_set_text_fmt(s_cur, "Atual no inversor: %s", v1);
        } else {
            lv_label_set_text(s_cur, "Atual no inversor: lendo...");
        }
    }

    bool busy = s.set.res == INV_SET_BUSY;
    bool can  = s.online && s.cfg_valid && !busy && s_sel >= 0;
    lv_obj_set_state(s_btn_wr, LV_STATE_DISABLED, !can);

    if (busy) {
        lv_label_set_text(s_res, "Gravando e conferindo...");
        lv_obj_set_style_text_color(s_res, C_MUTED, 0);
    } else if (s.set.seq != s_last_seq) {          /* resultado novo */
        s_last_seq = s.set.seq;
        const pdef_t *d = NULL;
        for (int i = 0; i < NP; i++) if (P[i].no == s.set.param) { d = &P[i]; break; }
        lv_color_t c = C_FAIL;
        switch (s.set.res) {
        case INV_SET_OK:
            c = C_OK;
            if (d && d->kind != K_SOC2_H && d->kind != K_SOC2_L) {
                fmt_val(d, s.set.readback, v1, sizeof v1);
                snprintf(b, sizeof b, "OK: %s gravado e conferido", v1);
            } else {
                snprintf(b, sizeof b, "OK: 0x%02X = 0x%04X conferido", s.set.param, s.set.readback);
            }
            break;
        case INV_SET_NAK:
            snprintf(b, sizeof b, "Recusado (NAK) pelo inversor: 0x%02X", s.set.param);
            break;
        case INV_SET_TIMEOUT:
            snprintf(b, sizeof b, "Sem resposta do inversor: 0x%02X", s.set.param);
            break;
        case INV_SET_MISMATCH:
            c = C_WARN;
            if (d && d->kind == K_NUM) {
                fmt_val(d, s.set.value, v1, sizeof v1);
                fmt_val(d, s.set.readback, v2, sizeof v2);
                snprintf(b, sizeof b, "ACK, mas lido %s (enviado %s)", v2, v1);
            } else {
                snprintf(b, sizeof b, "ACK, mas lido 0x%04X (enviado 0x%04X)", s.set.readback, s.set.value);
            }
            break;
        default: b[0] = '\0'; break;
        }
        lv_label_set_text(s_res, b);
        lv_obj_set_style_text_color(s_res, c, 0);
        if (s_sel >= 0 && s.cfg_valid) { s_edit = cur_value(&P[s_sel], &s); show_edit(); }
    }
    lv_obj_set_flag(s_warn, LV_OBJ_FLAG_HIDDEN, s_sel < 0 || !P[s_sel].danger);
}

/* -------------------------------------------------------------- construcao */
static lv_obj_t *mk_label(lv_obj_t *p, const lv_font_t *f, lv_color_t c, const char *t)
{
    lv_obj_t *l = lv_label_create(p);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, c, 0);
    lv_label_set_text(l, t);
    return l;
}

static lv_obj_t *mk_btn(lv_obj_t *p, const char *txt, lv_color_t bg, int32_t w, int32_t h)
{
    lv_obj_t *b = lv_button_create(p);
    lv_obj_set_size(b, w, h);
    lv_obj_set_style_bg_color(b, bg, 0);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_bg_color(b, C_BORDER, LV_STATE_DISABLED);
    lv_obj_t *l = mk_label(b, FONT_MID, C_TEXT, txt);
    lv_obj_center(l);
    return b;
}

void screen_inv_config(void)
{
    Tela_InvConfig = lv_obj_create(NULL);
    lv_obj_remove_flag(Tela_InvConfig, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(Tela_InvConfig, C_BG, 0);

    /* barra superior */
    lv_obj_t *bar = lv_obj_create(Tela_InvConfig);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(bar, 480, 30);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_style_bg_color(bar, C_CARD, 0);
    lv_obj_set_style_border_width(bar, 0, 0);
    lv_obj_set_style_radius(bar, 0, 0);
    lv_obj_set_style_pad_all(bar, 0, 0);

    lv_obj_t *back = mk_btn(bar, LV_SYMBOL_LEFT " Voltar", C_BORDER, 96, 26);
    lv_obj_align(back, LV_ALIGN_LEFT_MID, 2, 0);
    lv_obj_add_event_cb(back, ev_back, LV_EVENT_CLICKED, NULL);

    lv_obj_t *t = mk_label(bar, FONT_SM, C_TEXT, "Configuracao do inversor (teste)");
    lv_obj_align(t, LV_ALIGN_CENTER, 30, 0);

    s_led = lv_obj_create(bar);
    lv_obj_remove_flag(s_led, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(s_led, 10, 10);
    lv_obj_set_style_radius(s_led, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(s_led, 0, 0);
    lv_obj_align(s_led, LV_ALIGN_RIGHT_MID, -8, 0);

    /* lista de parametros */
    s_list = lv_obj_create(Tela_InvConfig);
    lv_obj_set_pos(s_list, 4, 34);
    lv_obj_set_size(s_list, 196, 282);
    lv_obj_set_style_bg_color(s_list, C_CARD, 0);
    lv_obj_set_style_border_color(s_list, C_BORDER, 0);
    lv_obj_set_style_radius(s_list, 8, 0);
    lv_obj_set_style_pad_all(s_list, 4, 0);
    lv_obj_set_style_pad_row(s_list, 2, 0);
    lv_obj_set_flex_flow(s_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scrollbar_mode(s_list, LV_SCROLLBAR_MODE_AUTO);

    for (int i = 0; i < NP; i++) {
        lv_obj_t *r = lv_button_create(s_list);
        s_rows[i] = r;
        lv_obj_set_size(r, LV_PCT(100), 30);
        lv_obj_set_style_bg_opa(r, LV_OPA_TRANSP, 0);
        lv_obj_set_style_bg_opa(r, LV_OPA_COVER, LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(r, lv_color_hex(0x1F3550), LV_STATE_CHECKED);
        lv_obj_set_style_shadow_width(r, 0, 0);
        lv_obj_set_style_radius(r, 6, 0);
        lv_obj_set_style_pad_hor(r, 6, 0);
        lv_obj_t *l = mk_label(r, FONT_SM, P[i].danger ? C_WARN : C_TEXT, "");
        lv_label_set_text_fmt(l, "%02Xh %s", P[i].no, P[i].name);
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_size(l, 172, lv_font_get_line_height(FONT_SM));   /* 1 linha, "..." */
        lv_obj_align(l, LV_ALIGN_LEFT_MID, 0, 0);
        lv_obj_add_event_cb(r, ev_row, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    }

    /* painel de edicao */
    lv_obj_t *pn = lv_obj_create(Tela_InvConfig);
    lv_obj_remove_flag(pn, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(pn, 206, 34);
    lv_obj_set_size(pn, 270, 282);
    lv_obj_set_style_bg_color(pn, C_CARD, 0);
    lv_obj_set_style_border_color(pn, C_BORDER, 0);
    lv_obj_set_style_radius(pn, 8, 0);
    lv_obj_set_style_pad_all(pn, 8, 0);

    s_name = mk_label(pn, FONT_MID, C_TEXT, "Selecione um parametro");
    lv_obj_set_pos(s_name, 0, 0);
    s_info = mk_label(pn, FONT_SM, C_MUTED, "");
    lv_obj_set_pos(s_info, 0, 24);
    s_cur  = mk_label(pn, FONT_SM, C_MUTED, "");
    lv_obj_set_pos(s_cur, 0, 44);

    s_minus = mk_btn(pn, LV_SYMBOL_MINUS, C_BORDER, 52, 48);
    lv_obj_set_pos(s_minus, 0, 74);
    lv_obj_add_event_cb(s_minus, ev_step, LV_EVENT_CLICKED, (void *)(intptr_t)-1);
    lv_obj_add_event_cb(s_minus, ev_step, LV_EVENT_LONG_PRESSED_REPEAT, (void *)(intptr_t)-1);
    s_plus = mk_btn(pn, LV_SYMBOL_PLUS, C_BORDER, 52, 48);
    lv_obj_set_pos(s_plus, 202, 74);
    lv_obj_add_event_cb(s_plus, ev_step, LV_EVENT_CLICKED, (void *)(intptr_t)+1);
    lv_obj_add_event_cb(s_plus, ev_step, LV_EVENT_LONG_PRESSED_REPEAT, (void *)(intptr_t)+1);
    s_val = mk_label(pn, FONT_BIG, C_TEXT, "--");
    lv_obj_set_width(s_val, 140);
    lv_obj_set_style_text_align(s_val, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s_val, 57, 86);

    s_dd = lv_dropdown_create(pn);
    lv_obj_set_pos(s_dd, 0, 78);
    lv_obj_set_width(s_dd, 254);
    lv_obj_set_style_text_font(s_dd, FONT_MID, 0);
    lv_obj_set_style_bg_color(s_dd, C_BORDER, 0);
    lv_obj_set_style_text_color(s_dd, C_TEXT, 0);
    lv_obj_set_style_border_width(s_dd, 0, 0);
    lv_obj_t *ddl = lv_dropdown_get_list(s_dd);
    lv_obj_set_style_bg_color(ddl, C_BORDER, 0);
    lv_obj_set_style_text_color(ddl, C_TEXT, 0);
    lv_obj_set_style_text_font(ddl, FONT_MID, 0);
    lv_obj_set_style_bg_color(ddl, C_ACCENT, LV_PART_SELECTED | LV_STATE_CHECKED);
    lv_obj_add_event_cb(s_dd, ev_dd, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_flag(s_dd, LV_OBJ_FLAG_HIDDEN);

    s_warn = mk_label(pn, FONT_SM, C_WARN, LV_SYMBOL_WARNING " Altera o funcionamento");
    lv_obj_set_pos(s_warn, 0, 132);
    lv_obj_add_flag(s_warn, LV_OBJ_FLAG_HIDDEN);

    s_btn_wr = mk_btn(pn, LV_SYMBOL_SAVE " Gravar", C_ACCENT, 122, 44);
    lv_obj_set_pos(s_btn_wr, 0, 158);
    lv_obj_add_event_cb(s_btn_wr, ev_write, LV_EVENT_CLICKED, NULL);
    s_btn_rd = mk_btn(pn, LV_SYMBOL_REFRESH " Reler", C_BORDER, 122, 44);
    lv_obj_set_pos(s_btn_rd, 132, 158);
    lv_obj_add_event_cb(s_btn_rd, ev_reload, LV_EVENT_CLICKED, NULL);

    lv_obj_t *sep = lv_obj_create(pn);
    lv_obj_set_size(sep, 254, 1);
    lv_obj_set_pos(sep, 0, 214);
    lv_obj_set_style_bg_color(sep, C_BORDER, 0);
    lv_obj_set_style_border_width(sep, 0, 0);

    s_res = mk_label(pn, FONT_SM, C_MUTED, "Resultado da ultima escrita aparece aqui.");
    lv_label_set_long_mode(s_res, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(s_res, 254);
    lv_obj_set_pos(s_res, 0, 222);

    inv_snapshot_t s;
    inv_get_snapshot(&s);
    s_last_seq = s.set.seq;
    select_param(0x14);              /* comeca em "Bateria alta: desliga" (indice 20) */

    s_tmr = lv_timer_create(tmr_cb, 300, NULL);
}

void screen_inv_config_show(void)
{
    if (!Tela_InvConfig) screen_inv_config();
    lv_screen_load_anim(Tela_InvConfig, LV_SCR_LOAD_ANIM_MOVE_LEFT, 200, 0, false);
}
