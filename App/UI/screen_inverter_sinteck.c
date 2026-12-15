/*
 * screen_inverter_sinteck.c
 *
 *  Created on: 4 de dez. de 2026
 *      Author: rinaldo.santos
 */
#include <stdio.h>
#include <math.h>
#include "screen_inverter_sinteck.h"
#include "screen_inverter_sinteck_2.h"
#include "screen_inverter_readings.h"
#include "screen_inverter_config.h"
#include "screen_inverter_faillist.h"
#include "power_flow.h"
#include "power_flow_screens.h"
#include "../src/inv_port_stm32h5.h"

#define TAB_SETA_COUNT 5

extern void power_flow_demo_create(void);

LV_FONT_DECLARE(lv_rubik_bold_11);
LV_FONT_DECLARE(lv_rubik_bold_14);

LV_FONT_DECLARE(lv_rubik_italic_bold_20);
LV_FONT_DECLARE(lv_rubik_italic_bold_22);
LV_FONT_DECLARE(lv_rubik_italic_bold_40);

LV_FONT_DECLARE(lv_rubik_regular_16);
LV_FONT_DECLARE(lv_rubik_regular_22);
LV_FONT_DECLARE(lv_rubik_regular_40);

LV_IMG_DECLARE(LEDS_VU_OFF);
LV_IMG_DECLARE(LEDS_VU_ON);

LV_IMG_DECLARE(BTN_READING);
LV_IMG_DECLARE(BTN_READING_P);
LV_IMG_DECLARE(BTN_CONFIG);
LV_IMG_DECLARE(BTN_CONFIG_P);
LV_IMG_DECLARE(BTN_FAIL);
LV_IMG_DECLARE(BTN_FAIL_P);

LV_IMG_DECLARE(ST_STANDBY);
LV_IMG_DECLARE(ST_FAST_CH);
LV_IMG_DECLARE(ST_FAST_DIS);
LV_IMG_DECLARE(ST_LOW_CH);
LV_IMG_DECLARE(ST_LOW_DIS);

void create_label_in_ph12(void);
void create_label_in_ph1(void);
void create_label_in_ph2(void);
void create_label_freq(void);
void create_label_current(void);
void create_label_power(void);
void create_label_clock(void);
void create_label_status_ok(void);
void create_label_status_fail(void);
void create_label_indic(void);
void create_battery_status(void);
void create_label_out_ph12(void);
void create_label_out_ph1(void);
void create_label_out_ph2(void);
void create_label_freq_out(void);
void create_vumeter_soc(void);
void create_buttons_menu(void);
void update_label_status(uint16_t fault);
void create_img_seta(void);
void update_img_seta(uint8_t value);

lv_obj_t *Tela_Inv_Sinteck;
lv_obj_t *img_inverter_sinteck;
lv_obj_t *text_ph12_value;
lv_obj_t *text_ph1_value;
lv_obj_t *text_ph2_value;
lv_obj_t *text_freq_value;
lv_obj_t *text_curr_value;
lv_obj_t *text_pot_value;
lv_obj_t *text_hora;
lv_obj_t *text_min;
lv_obj_t *text_bat_soc;
lv_obj_t *text_bat_v;
lv_obj_t *text_bat_a;
lv_obj_t *text_ph12_out_value;
lv_obj_t *text_ph1_out_value;
lv_obj_t *text_ph2_out_value;
lv_obj_t *text_freq_out_value;
lv_obj_t *text_sts;
lv_obj_t *ui_Indicator;
lv_obj_t *bt_readings;
lv_obj_t *bt_config;
lv_obj_t *bt_faillist;

lv_obj_t *ui_frame_status_ok;
lv_obj_t *text_status_ok;
lv_obj_t *text_status_ok_v;
lv_obj_t *text_status_ok_sym;

lv_obj_t *ui_frame_status_fail;
lv_obj_t *text_status_fail;
lv_obj_t *text_status_fail_v;
lv_obj_t *text_status_fail_sym;

lv_obj_t *img_inverter_seta;

static lv_timer_t *s_timer_inv;

static const lv_img_dsc_t * const TAB_SETA[TAB_SETA_COUNT] = {
    &ST_STANDBY,   // value = 0
    &ST_FAST_CH,   // value = 1
    &ST_FAST_DIS,  // value = 2
    &ST_LOW_CH,    // value = 3
    &ST_LOW_DIS    // value = 4
};

static lv_obj_t * s_inv1[PF1_COUNT];

static const char * TAB_TEXT[TAB_SETA_COUNT] = {
		"STAND BY",
		"FAST CHARGE",
		"FAST DISCH.",
		"SLOW CHARGE",
		"SLOW DISCH."
};

static uint32_t screen_saver = 0;

int32_t maplvgl(double value, double in_min, double in_max, double out_min, double out_max)
{
    double out;

    out = (value - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;

    return (int32_t)out;
}

void sw_screen_saver(void)
{
	// Stop Update
	lv_timer_del(s_timer_inv);

	// Cria a próxima tela antes de carregar
	screen_inverter_sinteck_2();

	// auto_del = true vai deletar a Tela_Main automaticamente ao fim da animação
	lv_screen_load_anim(Tela_Inv_Sinteck_2, LV_SCREEN_LOAD_ANIM_FADE_IN, 1000, 500, true);
}

static void update_inv(lv_timer_t *t)
{
	inv_snapshot_t s;
    inv_get_snapshot(&s);
    const inv_realtime_t *r = &s.rt;

    // IN
    lv_label_set_text_fmt(text_ph12_value, "%.0f V", (double)r->grid_v);
    lv_label_set_text_fmt(text_ph1_value, "%.0f V", (double)r->grid1_v);
    lv_label_set_text_fmt(text_ph2_value, "%.0f V", (double)r->grid1_v);

    // OUT
    float out_v = r->inv_v > 50.0f ? r->inv_v : r->grid_v;
/*
    if(out_v > 50.0f) {
    	power_flow_screen_set_state(PF_FLOW_GRID_LOAD, PF_STATE_FWD);
    	power_flow_screen_set_state(PF_FLOW_GRID_INV,  PF_STATE_FWD);

    	power_flow_screen_set_state(PF_FLOW_INV_LOAD,  PF_STATE_IDLE);
    }
    else {
    	power_flow_screen_set_state(PF_FLOW_GRID_LOAD, PF_STATE_IDLE);
    	power_flow_screen_set_state(PF_FLOW_GRID_INV,  PF_STATE_IDLE);

    	if(s.online)
    		power_flow_screen_set_state(PF_FLOW_INV_LOAD,  PF_STATE_FWD);
    }
*/
    float out_v1 = r->inv2_v > 50.0f ? r->inv_v : r->grid1_v;
    float out_v2 = r->inv2_v > 50.0f ? r->inv_v : r->grid1_v;

    lv_label_set_text_fmt(text_ph12_out_value, "%.0f V", (double)out_v);
    lv_label_set_text_fmt(text_ph1_out_value, "%.0f V", (double)out_v1);
    lv_label_set_text_fmt(text_ph2_out_value, "%.0f V", (double)out_v2);
    lv_label_set_text_fmt(text_freq_out_value, "%.0f Hz", (double)r->inv_hz);

    //
    lv_label_set_text_fmt(text_freq_value, "%.0f Hz", (double)r->grid_hz);
    lv_label_set_text_fmt(text_curr_value, "%.0f A", (double)(r->load_a + r->load2_a));
    lv_label_set_text_fmt(text_pot_value, "%.1f W", LV_ABS((double)(r->load_w + r->load2_w) / 1000));

    lv_label_set_text_fmt(text_hora, "%02u:%02u", s.rtc.hh, s.rtc.mi);

    // Bateria
    lv_label_set_text_fmt(text_bat_soc, "%.0f %%", (double)r->soc);
    lv_label_set_text_fmt(text_bat_v, "%.1f V", (double)r->bat_v);
    lv_label_set_text_fmt(text_bat_a, "%.1f A", (double)(r->bat_chg_a - r->bat_dis_a));
    // Update Vu-Meter
    lv_slider_set_value(ui_Indicator, 0, LV_ANIM_OFF);
    lv_slider_set_value(ui_Indicator, maplvgl((double)r->soc, 0, 100.0, 0, 35), LV_ANIM_OFF);

    // Status
    update_label_status(r->fault_code);

    // Seta
    update_img_seta(0);

    // Linhas
    if(r->mode == 0xBB) {
    	power_flow_screen_set_state(s_inv1[PF1_GRID_LOAD], PF_STATE_FWD);
    	power_flow_screen_set_state(s_inv1[PF1_GRID_INV],  PF_STATE_FWD);

    	power_flow_screen_set_state(s_inv1[PF1_INV_LOAD],  PF_STATE_IDLE);
    }
    else if(r->mode == 0xAA) {
    	power_flow_screen_set_state(s_inv1[PF1_GRID_LOAD], PF_STATE_IDLE);
    	power_flow_screen_set_state(s_inv1[PF1_GRID_INV],  PF_STATE_IDLE);

    	power_flow_screen_set_state(s_inv1[PF1_INV_LOAD],  PF_STATE_FWD);
    }
    else {
    	power_flow_screen_set_state(s_inv1[PF1_GRID_LOAD], PF_STATE_IDLE);
    	power_flow_screen_set_state(s_inv1[PF1_GRID_INV],  PF_STATE_IDLE);

    	power_flow_screen_set_state(s_inv1[PF1_INV_LOAD],  PF_STATE_IDLE);
    }
    // PV
    if(r->pv1_v > 50.0f || r->pv2_v > 50.0f) {
    	power_flow_screen_set_state(s_inv1[PF1_PV_INV],    PF_STATE_FWD);
    }
    else {
    	power_flow_screen_set_state(s_inv1[PF1_PV_INV],    PF_STATE_IDLE);
    }

    // Bateria Carga / Descarga
    float i = r->bat_chg_a - r->bat_dis_a;
    if (i >  0.6f) power_flow_screen_set_state(s_inv1[PF1_BAT_INV],   PF_STATE_REV);
    else if (i < -0.6f) power_flow_screen_set_state(s_inv1[PF1_BAT_INV],   PF_STATE_FWD);
    else power_flow_screen_set_state(s_inv1[PF1_BAT_INV],   PF_STATE_IDLE);

    // Screen Saver 1min.
    screen_saver++;
    if(screen_saver > 60) {
    	screen_saver = 0;
    	sw_screen_saver();
    }
}

static void event_screen_inverter(lv_event_t * e)
{
	lv_event_code_t code = lv_event_get_code(e);

	if(code == LV_EVENT_CLICKED) {
		// Stop Update
		lv_timer_del(s_timer_inv);

		// Cria a próxima tela antes de carregar
		screen_inverter_sinteck_2();

		// auto_del = true vai deletar a Tela_Main automaticamente ao fim da animação
		lv_screen_load_anim(Tela_Inv_Sinteck_2, LV_SCREEN_LOAD_ANIM_NONE, 0, 0, true);
	 }
}

void screen_inverter_sinteck(void)
{
	screen_saver = 0;

    Tela_Inv_Sinteck = lv_obj_create(NULL);
	lv_obj_clear_flag(Tela_Inv_Sinteck, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
	lv_obj_set_style_bg_color(Tela_Inv_Sinteck, lv_color_hex(0x000000), 0);
	lv_obj_set_style_bg_grad_color(Tela_Inv_Sinteck, lv_color_hex(0x000000), 0);

	// Imagem de Fundo
	img_inverter_sinteck = lv_img_create(Tela_Inv_Sinteck);
	//lv_img_set_src(img_fundo_inverter, &INVERTER);
	lv_img_set_src(img_inverter_sinteck, "S:/INVERTER_L.bin");
	lv_obj_set_pos(img_inverter_sinteck, 0, 0);

	lv_obj_add_flag(img_inverter_sinteck, LV_OBJ_FLAG_CLICKABLE);
	lv_obj_add_event_cb(img_inverter_sinteck, event_screen_inverter, LV_EVENT_ALL, NULL);
	//
	//power_flow_screen_init(Tela_Inv_Sinteck);
	 power_flow_screen_create(Tela_Inv_Sinteck, &pf_screen_inverter1, s_inv1);

    /* Same state as the INVERTER_1 figure (stand-by / bypass) */
    power_flow_screen_set_state(s_inv1[PF1_GRID_LOAD], PF_STATE_IDLE);
    power_flow_screen_set_state(s_inv1[PF1_GRID_INV],  PF_STATE_IDLE);
    power_flow_screen_set_state(s_inv1[PF1_INV_LOAD],  PF_STATE_IDLE);
    power_flow_screen_set_state(s_inv1[PF1_PV_INV],    PF_STATE_IDLE);
    power_flow_screen_set_state(s_inv1[PF1_BAT_INV],   PF_STATE_IDLE);

    // Label PH1+2
	create_label_in_ph12();
    create_label_in_ph1();
    create_label_in_ph2();
    //
    create_label_freq();
    create_label_current();
    create_label_power();
    //
    create_label_clock();
    //
    create_label_status_fail();
    create_label_status_ok();
	lv_obj_add_flag(ui_frame_status_ok, LV_OBJ_FLAG_HIDDEN);
	lv_obj_add_flag(ui_frame_status_fail, LV_OBJ_FLAG_HIDDEN);
    //
    create_label_indic();
    //
    create_battery_status();
    //
    create_label_out_ph12();
    create_label_out_ph1();
    create_label_out_ph2();
    create_label_freq_out();

    //
    create_img_seta();
    //
    create_vumeter_soc();
    //
    create_buttons_menu();

    s_timer_inv = lv_timer_create(update_inv, 1000, NULL);
    update_inv(s_timer_inv);
}

void screen_inverter_sinteck_show(void)
{
    if (!Tela_Inv_Sinteck) screen_inverter_sinteck();
    lv_screen_load_anim(Tela_Inv_Sinteck, LV_SCR_LOAD_ANIM_FADE_IN, 200, 0, false);
}

void create_label_in_ph12(void)
{
	// Text PH1+2
    lv_obj_t * text_ph12 = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_ph12, LV_SIZE_CONTENT);
    lv_obj_set_height(text_ph12, LV_SIZE_CONTENT);
    lv_label_set_text(text_ph12, "Ph 1+2:");
    lv_obj_set_style_text_color(text_ph12, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_ph12, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_ph12, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_ph12, 9, 7);

    // Text PH1+2 IN
    lv_obj_t * text_ph12_in = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_ph12_in, LV_SIZE_CONTENT);
    lv_obj_set_height(text_ph12_in, LV_SIZE_CONTENT);
    lv_label_set_text(text_ph12_in, "IN");
    lv_obj_set_style_text_color(text_ph12_in, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_ph12_in, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_ph12_in, &lv_rubik_bold_14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_ph12_in, 18, 19);

    // Text PH1+2 Volts
    text_ph12_value = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_ph12_value, 80); // Largura fixa necessária para o alinhamento interno funcionar
    lv_obj_set_height(text_ph12_value, LV_SIZE_CONTENT);
    lv_label_set_text_fmt(text_ph12_value, "%.0f V", (double)0.0);
    lv_obj_set_style_text_color(text_ph12_value, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_ph12_value, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_ph12_value, &lv_rubik_italic_bold_20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(text_ph12_value, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_ph12_value, 34, 12);
}

void create_label_in_ph1(void)
{
	// Text PH1+2
    lv_obj_t * text_ph1 = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_ph1, LV_SIZE_CONTENT);
    lv_obj_set_height(text_ph1, LV_SIZE_CONTENT);
    lv_label_set_text(text_ph1, "Phase 1:");
    lv_obj_set_style_text_color(text_ph1, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_ph1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_ph1, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_ph1, 128, 7);

    // Text PH1 IN
    lv_obj_t * text_ph1_in = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_ph1_in, LV_SIZE_CONTENT);
    lv_obj_set_height(text_ph1_in, LV_SIZE_CONTENT);
    lv_label_set_text(text_ph1_in, "IN");
    lv_obj_set_style_text_color(text_ph1_in, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_ph1_in, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_ph1_in, &lv_rubik_bold_14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_ph1_in, 139, 19);

    // Text PH1 Volts
    text_ph1_value = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_ph1_value, 80);
    lv_obj_set_height(text_ph1_value, LV_SIZE_CONTENT);
    lv_label_set_text_fmt(text_ph1_value, "%.0f V", (double)0.0);
    lv_obj_set_style_text_color(text_ph1_value, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_ph1_value, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_ph1_value, &lv_rubik_italic_bold_20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(text_ph1_value, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_ph1_value, 153, 12);
}

void create_label_in_ph2(void)
{
	// Text PH2
    lv_obj_t * text_ph2 = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_ph2, LV_SIZE_CONTENT);
    lv_obj_set_height(text_ph2, LV_SIZE_CONTENT);
    lv_label_set_text(text_ph2, "Phase 2:");
    lv_obj_set_style_text_color(text_ph2, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_ph2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_ph2, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_ph2, 246, 7);

    // Text PH2 IN
    lv_obj_t * text_ph2_in = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_ph2_in, LV_SIZE_CONTENT);
    lv_obj_set_height(text_ph2_in, LV_SIZE_CONTENT);
    lv_label_set_text(text_ph2_in, "IN");
    lv_obj_set_style_text_color(text_ph2_in, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_ph2_in, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_ph2_in, &lv_rubik_bold_14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_ph2_in, 258, 19);

    // Text PH2 Volts
    text_ph2_value = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_ph2_value, 80);
    lv_obj_set_height(text_ph2_value, LV_SIZE_CONTENT);
    lv_label_set_text_fmt(text_ph2_value, "%.0f V", (double)0.0);
    lv_obj_set_style_text_color(text_ph2_value, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_ph2_value, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_ph2_value, &lv_rubik_italic_bold_20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(text_ph2_value, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_ph2_value, 272, 12);
}

void create_label_freq(void)
{
	// Text Freq
    lv_obj_t * text_freq = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_freq, LV_SIZE_CONTENT);
    lv_obj_set_height(text_freq, LV_SIZE_CONTENT);
    lv_label_set_text(text_freq, "Freq:");
    lv_obj_set_style_text_color(text_freq, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_freq, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_freq, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_freq, 9, 48);

    // Text Freq Value
    text_freq_value = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_freq_value, 80);
    lv_obj_set_height(text_freq_value, LV_SIZE_CONTENT);
    lv_label_set_text_fmt(text_freq_value, "%.0f Hz", (double)0.0);
    lv_obj_set_style_text_color(text_freq_value, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_freq_value, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_freq_value, &lv_rubik_italic_bold_20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(text_freq_value, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_freq_value, 35, 52);
}

void create_label_current(void)
{
	// Text Current
    lv_obj_t * text_current = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_current, LV_SIZE_CONTENT);
    lv_obj_set_height(text_current, LV_SIZE_CONTENT);
    lv_label_set_text(text_current, "Curr:");
    lv_obj_set_style_text_color(text_current, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_current, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_current, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_current, 128, 48);

    // Text Freq Value
    text_curr_value = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_curr_value, 80);
    lv_obj_set_height(text_curr_value, LV_SIZE_CONTENT);
    lv_label_set_text_fmt(text_curr_value, "%.0f A", (double)0.0);
    lv_obj_set_style_text_color(text_curr_value, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_curr_value, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_curr_value, &lv_rubik_italic_bold_20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(text_curr_value, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_curr_value, 154, 52);
}

void create_label_power(void)
{
	// Text Potencia
    lv_obj_t * text_pot = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_pot, LV_SIZE_CONTENT);
    lv_obj_set_height(text_pot, LV_SIZE_CONTENT);
    lv_label_set_text(text_pot, "Cons:");
    lv_obj_set_style_text_color(text_pot, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_pot, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_pot, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_pot, 247, 48);

    // Text Potencia Value
    text_pot_value = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_pot_value, 80);
    lv_obj_set_height(text_pot_value, LV_SIZE_CONTENT);
    lv_label_set_text_fmt(text_pot_value, "%.0f W", (double)0.0);
    lv_obj_set_style_text_color(text_pot_value, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_pot_value, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_pot_value, &lv_rubik_italic_bold_20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(text_pot_value, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_pot_value, 270, 52);
}

void create_label_clock(void)
{
	// Text Hora:Minuto
    text_hora = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_hora, LV_SIZE_CONTENT);
    lv_obj_set_height(text_hora, LV_SIZE_CONTENT);
    lv_label_set_text(text_hora, "00:00");
    lv_obj_set_style_text_color(text_hora, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_hora, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_hora, &lv_rubik_regular_40, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_hora, 364, 41);
}

void create_label_status_ok(void)
{
	// Frame
    ui_frame_status_ok = lv_obj_create(Tela_Inv_Sinteck);
    lv_obj_set_width(ui_frame_status_ok, 115);
    lv_obj_set_height(ui_frame_status_ok, 35);
    lv_obj_set_x(ui_frame_status_ok, 362);
    lv_obj_set_y(ui_frame_status_ok, 6);
    lv_obj_remove_flag(ui_frame_status_ok, LV_OBJ_FLAG_SCROLLABLE);      /// Flags
    lv_obj_set_style_radius(ui_frame_status_ok, 4, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_set_style_bg_color(ui_frame_status_ok, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(ui_frame_status_ok, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_set_style_bg_opa(ui_frame_status_ok, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

	// Text Status
    text_status_ok = lv_label_create(ui_frame_status_ok);
    lv_obj_set_width(text_status_ok, LV_SIZE_CONTENT);
    lv_obj_set_height(text_status_ok, LV_SIZE_CONTENT);
    lv_label_set_text(text_status_ok, "STS:");

    lv_obj_set_style_text_color(text_status_ok, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_status_ok, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_status_ok, &lv_rubik_regular_16, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(text_status_ok, ui_frame_status_ok, LV_ALIGN_LEFT_MID, -14, 0);

    // Text Status Value
    text_status_ok_v = lv_label_create(ui_frame_status_ok);
    lv_obj_set_width(text_status_ok_v, LV_SIZE_CONTENT);
    lv_obj_set_height(text_status_ok_v, LV_SIZE_CONTENT);
    lv_label_set_text(text_status_ok_v, "OK");
    lv_obj_set_style_text_color(text_status_ok_v, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_set_style_text_opa(text_status_ok_v, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_status_ok_v, &lv_rubik_regular_22, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(text_status_ok_v, ui_frame_status_ok, LV_ALIGN_CENTER, 8, 0);

	// Text Status_sym
    text_status_ok_sym = lv_label_create(ui_frame_status_ok);
    lv_obj_set_width(text_status_ok_sym, LV_SIZE_CONTENT);
    lv_obj_set_height(text_status_ok_sym, LV_SIZE_CONTENT);
    lv_label_set_text(text_status_ok_sym, LV_SYMBOL_OK);
    lv_obj_set_style_text_color(text_status_ok_sym, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_set_style_text_opa(text_status_ok_sym, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_status_ok_sym, &lv_font_montserrat_18, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(text_status_ok_sym, ui_frame_status_ok, LV_ALIGN_RIGHT_MID, 13, -4);
}

void create_label_status_fail(void)
{
	// Frame
    ui_frame_status_fail = lv_obj_create(Tela_Inv_Sinteck);
    lv_obj_set_width(ui_frame_status_fail, 115);
    lv_obj_set_height(ui_frame_status_fail, 35);
    lv_obj_set_x(ui_frame_status_fail, 362);
    lv_obj_set_y(ui_frame_status_fail, 6);
    lv_obj_remove_flag(ui_frame_status_fail, LV_OBJ_FLAG_SCROLLABLE);      /// Flags
    lv_obj_set_style_radius(ui_frame_status_fail, 4, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_set_style_bg_color(ui_frame_status_fail, lv_color_hex(0xFF0000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(ui_frame_status_fail, lv_color_hex(0xFF0000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_frame_status_fail, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

	// Text Status
    text_status_fail = lv_label_create(ui_frame_status_fail);
    lv_obj_set_width(text_status_fail, LV_SIZE_CONTENT);
    lv_obj_set_height(text_status_fail, LV_SIZE_CONTENT);
    lv_label_set_text(text_status_fail, "STS:");

    lv_obj_set_style_text_color(text_status_fail, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_set_style_text_opa(text_status_fail, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_status_fail, &lv_rubik_regular_16, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(text_status_fail, ui_frame_status_fail, LV_ALIGN_LEFT_MID, -14, 0);

    // Text Status Value
    text_status_fail_v = lv_label_create(ui_frame_status_fail);
    lv_obj_set_width(text_status_fail_v, LV_SIZE_CONTENT);
    lv_obj_set_height(text_status_fail_v, LV_SIZE_CONTENT);
    lv_label_set_text_fmt(text_status_fail_v, "F:%02d", 15);
    lv_obj_set_style_text_color(text_status_fail_v, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_set_style_text_opa(text_status_fail_v, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_status_fail_v, &lv_rubik_regular_22, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(text_status_fail_v, ui_frame_status_fail, LV_ALIGN_CENTER, 8, 0);

	// Text Status_sym
    text_status_fail_sym = lv_label_create(ui_frame_status_fail);
    lv_obj_set_width(text_status_fail_sym, LV_SIZE_CONTENT);
    lv_obj_set_height(text_status_fail_sym, LV_SIZE_CONTENT);
    lv_label_set_text(text_status_fail_sym, LV_SYMBOL_CLOSE);
    lv_obj_set_style_text_color(text_status_fail_sym, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_set_style_text_opa(text_status_fail_sym, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_status_fail_sym, &lv_font_montserrat_18, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(text_status_fail_sym, ui_frame_status_fail, LV_ALIGN_RIGHT_MID, 13, -4);
}

void update_label_status(uint16_t fault)
{
	inv_snapshot_t s;
    inv_get_snapshot(&s);
    const inv_realtime_t *r = &s.rt;

	if(fault != 0) {
		lv_obj_add_flag(ui_frame_status_ok, LV_OBJ_FLAG_HIDDEN);
		lv_obj_clear_flag(ui_frame_status_fail, LV_OBJ_FLAG_HIDDEN);

		// Atualiza Texto
		lv_label_set_text_fmt(text_status_fail_v, "F:%02d", r->fault_code);
	}
	else {
		lv_obj_add_flag(ui_frame_status_fail, LV_OBJ_FLAG_HIDDEN);
		lv_obj_clear_flag(ui_frame_status_ok, LV_OBJ_FLAG_HIDDEN);
	}
}

void create_label_indic(void)
{
    // Text Utility
	lv_obj_t * text_utility = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_utility, LV_SIZE_CONTENT);
    lv_obj_set_height(text_utility, LV_SIZE_CONTENT);
    lv_label_set_text(text_utility, "UTILITY");
    lv_obj_set_style_text_color(text_utility, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_utility, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_utility, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_utility, 3, 84);

    // Text Load
	lv_obj_t * text_load = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_load, LV_SIZE_CONTENT);
    lv_obj_set_height(text_load, LV_SIZE_CONTENT);
    lv_label_set_text(text_load, "LOAD");
    lv_obj_set_style_text_color(text_load, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_load, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_load, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_load, 239, 84);

    // Text Battery Bank
	lv_obj_t * text_battery = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_battery, LV_SIZE_CONTENT);
    lv_obj_set_height(text_battery, LV_SIZE_CONTENT);
    lv_label_set_text(text_battery, "BATTERY BANK");
    lv_obj_set_style_text_color(text_battery, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_battery, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_battery, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_battery, 280, 84);

    // Text Battery Status
	lv_obj_t * text_battery_s = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_battery_s, LV_SIZE_CONTENT);
    lv_obj_set_height(text_battery_s, LV_SIZE_CONTENT);
    lv_label_set_text(text_battery_s, "BATTERY STATUS");
    lv_obj_set_style_text_color(text_battery_s, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_battery_s, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_battery_s, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_battery_s, 376, 84);

    // Text AUX-PV
	lv_obj_t * text_pv = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_pv, LV_SIZE_CONTENT);
    lv_obj_set_height(text_pv, LV_SIZE_CONTENT);
    lv_label_set_text(text_pv, "AUX-PV");
    lv_obj_set_style_text_color(text_pv, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_pv, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_pv, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_pv, 3, 182);

    // Text INVERTER
	lv_obj_t * text_inverter = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_inverter, LV_SIZE_CONTENT);
    lv_obj_set_height(text_inverter, LV_SIZE_CONTENT);
    lv_label_set_text(text_inverter, "INVERTER");
    lv_obj_set_style_text_color(text_inverter, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_inverter, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_inverter, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_inverter, 93, 182);

    // Text BAT. LEVEL
	lv_obj_t * text_level = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_level, LV_SIZE_CONTENT);
    lv_obj_set_height(text_level, LV_SIZE_CONTENT);
    lv_label_set_text(text_level, "BAT. LEVEL:");
    lv_obj_set_style_text_color(text_level, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_level, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_level, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_level, 300, 182);

    // Text STANDY BY
	text_sts = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_sts, 90);
    lv_obj_set_height(text_sts, LV_SIZE_CONTENT);
    lv_label_set_text(text_sts, "STAND BY");
    lv_obj_set_style_text_color(text_sts, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_sts, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_sts, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(text_sts, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_sts, 380, 182);
}

void create_battery_status(void)
{
    // Text Battery SOC %
	text_bat_soc = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_bat_soc, 80);
    lv_obj_set_height(text_bat_soc, LV_SIZE_CONTENT);
    lv_label_set_text_fmt(text_bat_soc, "%.0f %%", (double)0.0);
    lv_obj_set_style_text_color(text_bat_soc, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_bat_soc, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_bat_soc, &lv_rubik_italic_bold_20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(text_bat_soc, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_bat_soc, 239, 198);

    // Text Battery Volts
	text_bat_v = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_bat_v, 80);
    lv_obj_set_height(text_bat_v, LV_SIZE_CONTENT);
    lv_label_set_text_fmt(text_bat_v, "%.1f V", (double)0.0);
    lv_obj_set_style_text_color(text_bat_v, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_bat_v, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_bat_v, &lv_rubik_italic_bold_20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(text_bat_v, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_bat_v, 312, 198);

    // Text Battery AMP
	text_bat_a = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_bat_a, 80);
    lv_obj_set_height(text_bat_a, LV_SIZE_CONTENT);
    lv_label_set_text_fmt(text_bat_a, "%.1f A", (double)0.0);
    lv_obj_set_style_text_color(text_bat_a, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_bat_a, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_bat_a, &lv_rubik_italic_bold_20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(text_bat_a, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_bat_a, 397, 198);
}

void create_label_out_ph12(void)
{
	// Text PH1+2
    lv_obj_t * text_ph12 = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_ph12, LV_SIZE_CONTENT);
    lv_obj_set_height(text_ph12, LV_SIZE_CONTENT);
    lv_label_set_text(text_ph12, "Ph 1+2:");
    lv_obj_set_style_text_color(text_ph12, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_ph12, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_ph12, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_ph12, 9, 228);

    // Text PH1+2 IN
    lv_obj_t * text_ph12_in = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_ph12_in, LV_SIZE_CONTENT);
    lv_obj_set_height(text_ph12_in, LV_SIZE_CONTENT);
    lv_label_set_text(text_ph12_in, "OUT");
    lv_obj_set_style_text_color(text_ph12_in, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_ph12_in, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_ph12_in, &lv_rubik_bold_14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_ph12_in, 11, 240);

    // Text PH1+2 Volts
    text_ph12_out_value = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_ph12_out_value, 80);
    lv_obj_set_height(text_ph12_out_value, LV_SIZE_CONTENT);
    lv_label_set_text_fmt(text_ph12_out_value, "%.0f V", (double)0.0);
    lv_obj_set_style_text_color(text_ph12_out_value, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_ph12_out_value, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_ph12_out_value, &lv_rubik_italic_bold_20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(text_ph12_out_value, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_ph12_out_value, 34, 233);
}

void create_label_out_ph1(void)
{
	// Text PH1+2
    lv_obj_t * text_ph1 = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_ph1, LV_SIZE_CONTENT);
    lv_obj_set_height(text_ph1, LV_SIZE_CONTENT);
    lv_label_set_text(text_ph1, "Phase 1:");
    lv_obj_set_style_text_color(text_ph1, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_ph1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_ph1, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_ph1, 128, 228);

    // Text PH1 IN
    lv_obj_t * text_ph1_in = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_ph1_in, LV_SIZE_CONTENT);
    lv_obj_set_height(text_ph1_in, LV_SIZE_CONTENT);
    lv_label_set_text(text_ph1_in, "OUT");
    lv_obj_set_style_text_color(text_ph1_in, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_ph1_in, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_ph1_in, &lv_rubik_bold_14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_ph1_in, 130, 240);

    // Text PH1 Volts
    text_ph1_out_value = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_ph1_out_value, 80);
    lv_obj_set_height(text_ph1_out_value, LV_SIZE_CONTENT);
    lv_label_set_text_fmt(text_ph1_out_value, "%.0f V", (double)0.0);
    lv_obj_set_style_text_color(text_ph1_out_value, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_ph1_out_value, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_ph1_out_value, &lv_rubik_italic_bold_20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(text_ph1_out_value, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_ph1_out_value, 153, 233);
}

void create_label_out_ph2(void)
{
	// Text PH2
    lv_obj_t * text_ph2 = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_ph2, LV_SIZE_CONTENT);
    lv_obj_set_height(text_ph2, LV_SIZE_CONTENT);
    lv_label_set_text(text_ph2, "Phase 2:");
    lv_obj_set_style_text_color(text_ph2, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_ph2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_ph2, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_ph2, 246, 228);

    // Text PH2 OUT
    lv_obj_t * text_ph2_in = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_ph2_in, LV_SIZE_CONTENT);
    lv_obj_set_height(text_ph2_in, LV_SIZE_CONTENT);
    lv_label_set_text(text_ph2_in, "OUT");
    lv_obj_set_style_text_color(text_ph2_in, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_ph2_in, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_ph2_in, &lv_rubik_bold_14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_ph2_in, 248, 240);

    // Text PH2 Volts
    text_ph2_out_value = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_ph2_out_value, 80);
    lv_obj_set_height(text_ph2_out_value, LV_SIZE_CONTENT);
    lv_label_set_text_fmt(text_ph2_out_value, "%.0f V", (double)0.0);
    lv_obj_set_style_text_color(text_ph2_out_value, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_ph2_out_value, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_ph2_out_value, &lv_rubik_italic_bold_20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(text_ph2_out_value, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_ph2_out_value, 272, 233);
}

void create_label_freq_out(void)
{
	// Text Freq
    lv_obj_t * text_freq = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_freq, LV_SIZE_CONTENT);
    lv_obj_set_height(text_freq, LV_SIZE_CONTENT);
    lv_label_set_text(text_freq, "Freq:");
    lv_obj_set_style_text_color(text_freq, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_freq, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_freq, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_freq, 364, 228);

    // Text Freq Value
    text_freq_out_value = lv_label_create(Tela_Inv_Sinteck);
    lv_obj_set_width(text_freq_out_value, 80);
    lv_obj_set_height(text_freq_out_value, LV_SIZE_CONTENT);
    lv_label_set_text_fmt(text_freq_out_value, "%.0f Hz", (double)0.0);
    lv_obj_set_style_text_color(text_freq_out_value, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_freq_out_value, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_freq_out_value, &lv_rubik_italic_bold_20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(text_freq_out_value, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_freq_out_value, 390, 233);
}

void create_vumeter_soc(void)
{
    // VU-Meter SOC
    ui_Indicator = lv_slider_create(Tela_Inv_Sinteck);
    lv_obj_clear_flag(ui_Indicator, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_slider_set_range(ui_Indicator, 35, 0);
    lv_obj_set_width(ui_Indicator, 240);
    lv_obj_set_height(ui_Indicator, 28);
    lv_obj_set_x(ui_Indicator, 6);
    lv_obj_set_y(ui_Indicator, 197);

    lv_obj_set_style_radius(ui_Indicator, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_Indicator, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Indicator, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_main_stop(ui_Indicator, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_stop(ui_Indicator, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui_Indicator, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(ui_Indicator, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(ui_Indicator, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(ui_Indicator, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(ui_Indicator, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_src(ui_Indicator, &LEDS_VU_OFF, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_set_style_radius(ui_Indicator, 4, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_Indicator, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Indicator, 0, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_main_stop(ui_Indicator, 0, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_stop(ui_Indicator, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_src(ui_Indicator, &LEDS_VU_ON, LV_PART_INDICATOR | LV_STATE_DEFAULT);

    lv_obj_set_style_bg_color(ui_Indicator, lv_color_hex(0xFFFFFF), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Indicator, 0, LV_PART_KNOB | LV_STATE_DEFAULT);

    lv_slider_set_value(ui_Indicator, 0, LV_ANIM_OFF);
}

static void event_menu_readings(lv_event_t * e)
{
	lv_event_code_t code = lv_event_get_code(e);

	if(code == LV_EVENT_CLICKED) {
		// Stop Update
		lv_timer_del(s_timer_inv);

		// Cria a próxima tela antes de carregar
		Screen_inverter_readings();

		// auto_del = true vai deletar a Tela_Main automaticamente ao fim da animação
		lv_screen_load_anim(Tela_inverter_readings, LV_SCREEN_LOAD_ANIM_NONE, 0, 0, true);
	 }
}

static void event_menu_config(lv_event_t * e)
{
	lv_event_code_t code = lv_event_get_code(e);

	if(code == LV_EVENT_CLICKED) {
		// Stop Update
		lv_timer_del(s_timer_inv);

		// Cria a próxima tela antes de carregar
		Screen_inverter_config();

		// auto_del = true vai deletar a Tela_Main automaticamente ao fim da animação
		lv_screen_load_anim(Tela_inverter_config, LV_SCREEN_LOAD_ANIM_NONE, 0, 0, true);
	 }
}

static void event_menu_faillist(lv_event_t * e)
{
	lv_event_code_t code = lv_event_get_code(e);

	if(code == LV_EVENT_CLICKED) {
		// Stop Update
		lv_timer_del(s_timer_inv);

		// Cria a próxima tela antes de carregar
		Screen_inverter_faillist();

		// auto_del = true vai deletar a Tela_Main automaticamente ao fim da animação
		lv_screen_load_anim(Tela_inverter_faillist, LV_SCREEN_LOAD_ANIM_NONE, 0, 0, true);
	 }
}

void create_buttons_menu(void)
{
	// Button READINGS
	bt_readings = lv_imagebutton_create(Tela_Inv_Sinteck);
	lv_imagebutton_set_src(bt_readings, LV_IMAGEBUTTON_STATE_RELEASED, NULL, &BTN_READING, NULL);
	lv_imagebutton_set_src(bt_readings, LV_IMAGEBUTTON_STATE_PRESSED, NULL, &BTN_READING_P, NULL);
	lv_imagebutton_set_src(bt_readings, LV_IMAGEBUTTON_STATE_DISABLED, NULL, &BTN_READING, NULL);
	lv_imagebutton_set_src(bt_readings, LV_IMAGEBUTTON_STATE_CHECKED_PRESSED, NULL, &BTN_READING_P, NULL);
	lv_imagebutton_set_src(bt_readings, LV_IMAGEBUTTON_STATE_CHECKED_RELEASED, NULL, &BTN_READING, NULL);
	lv_imagebutton_set_src(bt_readings, LV_IMAGEBUTTON_STATE_CHECKED_DISABLED, NULL, &BTN_READING, NULL);
	lv_obj_add_state(bt_readings, LV_IMAGEBUTTON_STATE_RELEASED);
	lv_obj_set_pos(bt_readings, 5, 267);
	lv_obj_add_event_cb(bt_readings, event_menu_readings, LV_EVENT_ALL, NULL);

	// Button CONFIG
	bt_config = lv_imagebutton_create(Tela_Inv_Sinteck);
	lv_imagebutton_set_src(bt_config, LV_IMAGEBUTTON_STATE_RELEASED, NULL, &BTN_CONFIG, NULL);
	lv_imagebutton_set_src(bt_config, LV_IMAGEBUTTON_STATE_PRESSED, NULL, &BTN_CONFIG_P, NULL);
	lv_imagebutton_set_src(bt_config, LV_IMAGEBUTTON_STATE_DISABLED, NULL, &BTN_CONFIG, NULL);
	lv_imagebutton_set_src(bt_config, LV_IMAGEBUTTON_STATE_CHECKED_PRESSED, NULL, &BTN_CONFIG_P, NULL);
	lv_imagebutton_set_src(bt_config, LV_IMAGEBUTTON_STATE_CHECKED_RELEASED, NULL, &BTN_CONFIG, NULL);
	lv_imagebutton_set_src(bt_config, LV_IMAGEBUTTON_STATE_CHECKED_DISABLED, NULL, &BTN_CONFIG, NULL);
	lv_obj_add_state(bt_config, LV_IMAGEBUTTON_STATE_RELEASED);
	lv_obj_set_pos(bt_config, 162, 267);
	lv_obj_add_event_cb(bt_config, event_menu_config, LV_EVENT_ALL, NULL);

	// Button FAIL LIST
	bt_faillist = lv_imagebutton_create(Tela_Inv_Sinteck);
	lv_imagebutton_set_src(bt_faillist, LV_IMAGEBUTTON_STATE_RELEASED, NULL, &BTN_FAIL, NULL);
	lv_imagebutton_set_src(bt_faillist, LV_IMAGEBUTTON_STATE_PRESSED, NULL, &BTN_FAIL_P, NULL);
	lv_imagebutton_set_src(bt_faillist, LV_IMAGEBUTTON_STATE_DISABLED, NULL, &BTN_FAIL, NULL);
	lv_imagebutton_set_src(bt_faillist, LV_IMAGEBUTTON_STATE_CHECKED_PRESSED, NULL, &BTN_FAIL_P, NULL);
	lv_imagebutton_set_src(bt_faillist, LV_IMAGEBUTTON_STATE_CHECKED_RELEASED, NULL, &BTN_FAIL, NULL);
	lv_imagebutton_set_src(bt_faillist, LV_IMAGEBUTTON_STATE_CHECKED_DISABLED, NULL, &BTN_FAIL, NULL);
	lv_obj_add_state(bt_faillist, LV_IMAGEBUTTON_STATE_RELEASED);
	lv_obj_set_pos(bt_faillist, 320, 267);
	lv_obj_add_event_cb(bt_faillist, event_menu_faillist, LV_EVENT_ALL, NULL);
}

void update_img_seta(uint8_t value)
{
    if (img_inverter_seta == NULL) {
        return;
    }

    if (value >= TAB_SETA_COUNT) {
        value = 0; // fallback para ST_STANDBY
        lv_label_set_text(text_sts, "STAND BY");
    }

    lv_img_set_src(img_inverter_seta, TAB_SETA[value]);
    lv_label_set_text(text_sts, TAB_TEXT[value]);
}

void create_img_seta(void)
{
	// Imagem Seta
	img_inverter_seta = lv_img_create(Tela_Inv_Sinteck);
	lv_img_set_src(img_inverter_seta, &ST_STANDBY);
	lv_obj_set_pos(img_inverter_seta, 376, 96);
}
