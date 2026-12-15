/*
 * screen_inverter_sinteck_2.c
 *
 *  Created on: 11 de dez. de 2026
 *      Author: rinaldo.santos
 */
#include <stdio.h>
#include <math.h>
#include "screen_inverter_sinteck_2.h"
#include "screen_inverter_sinteck.h"
#include "power_flow.h"
#include "power_flow_screens.h"
#include "../src/inv_port_stm32h5.h"

void create_label_pv(void);
void create_label_acin(void);
void create_label_acout(void);
void create_label_storage(void);
void create_label_indic_2(void);

LV_FONT_DECLARE(Neue_Medium_14);
LV_FONT_DECLARE(lv_rubik_bold_11);
LV_FONT_DECLARE(lv_rubik_bold_12);
LV_FONT_DECLARE(lv_rubik_italic_bold_20);
LV_FONT_DECLARE(lv_rubik_italic_bold_40);
LV_FONT_DECLARE(lv_rubik_regular_32);

lv_obj_t *Tela_Inv_Sinteck_2;
lv_obj_t *img_inverter_sinteck_2;
lv_obj_t *bt_backmain_2;

lv_obj_t *text_pv_value;
lv_obj_t *text_acin_value;
lv_obj_t *text_acout_value;
lv_obj_t *text_bat_value;
lv_obj_t *text_sts_2;

static lv_timer_t *s_timer_inv_2;

static lv_obj_t * s_inva[PFA_COUNT];

static uint32_t screen_saver_2 = 0;

void sw_screen_saver_2(void)
{
	// Stop Update
	lv_timer_del(s_timer_inv_2);

	// Cria a próxima tela antes de carregar
	screen_inverter_sinteck();

	// auto_del = true vai deletar a Tela_Main automaticamente ao fim da animação
	lv_screen_load_anim(Tela_Inv_Sinteck, LV_SCREEN_LOAD_ANIM_FADE_IN, 1000, 500, true);
}

static void event_menu_back(lv_event_t * e)
{
	lv_event_code_t code = lv_event_get_code(e);

	if(code == LV_EVENT_CLICKED) {
		// Stop Update
		lv_timer_del(s_timer_inv_2);

		// Cria a próxima tela antes de carregar
		screen_inverter_sinteck();

		// auto_del = true vai deletar a Tela_Main automaticamente ao fim da animação
		lv_screen_load_anim(Tela_Inv_Sinteck, LV_SCREEN_LOAD_ANIM_NONE, 0, 0, true);
	 }
}

static void update_inv_2(lv_timer_t *t)
{
	inv_snapshot_t s;
    inv_get_snapshot(&s);
    const inv_realtime_t *r = &s.rt;

    float out_v = r->inv_v > 50.0f ? r->inv_v : r->grid_v;

	lv_label_set_text_fmt(text_pv_value,    "%.0f V", (double)(r->pv1_v + r->pv2_v));
	lv_label_set_text_fmt(text_acin_value,  "%.0f V", (double)r->grid_v);
	lv_label_set_text_fmt(text_acout_value, "%.0f V", (double)out_v);
	lv_label_set_text_fmt(text_bat_value,   "%.1f V", (double)r->bat_v);

	// Linhas
    // PV
    if(r->pv1_v > 50.0f || r->pv2_v > 50.0f) {
    	power_flow_screen_set_state(s_inva[PFA_PV_INV],    PF_STATE_FWD);
    }
    else {
    	power_flow_screen_set_state(s_inva[PFA_PV_INV],    PF_STATE_IDLE);
    }

    // Linhas
    if(r->mode == 0xBB) {
        power_flow_screen_set_state(s_inva[PFA_GRID_LOAD], PF_STATE_FWD);
        power_flow_screen_set_state(s_inva[PFA_GRID_INV],  PF_STATE_FWD);

        power_flow_screen_set_state(s_inva[PFA_INV_LOAD],  PF_STATE_IDLE);
    }
    else if(r->mode == 0xAA) {
        power_flow_screen_set_state(s_inva[PFA_GRID_LOAD], PF_STATE_IDLE);
        power_flow_screen_set_state(s_inva[PFA_GRID_INV],  PF_STATE_IDLE);

        power_flow_screen_set_state(s_inva[PFA_INV_LOAD],  PF_STATE_FWD);
    }
    else {
        power_flow_screen_set_state(s_inva[PFA_GRID_LOAD], PF_STATE_IDLE);
        power_flow_screen_set_state(s_inva[PFA_GRID_INV],  PF_STATE_IDLE);

        power_flow_screen_set_state(s_inva[PFA_INV_LOAD],  PF_STATE_IDLE);
    }

    // Bateria Carga / Descarga
    float i = r->bat_chg_a - r->bat_dis_a;

    power_flow_screen_set_state(s_inva[PFA_BAT_INV],   PF_STATE_IDLE);
    power_flow_screen_set_state(s_inva[PFA_INV_BAT],   PF_STATE_IDLE);

    if (i >  0.6f) power_flow_screen_set_state(s_inva[PFA_BAT_INV],   PF_STATE_REV);
    else if (i < -0.6f) power_flow_screen_set_state(s_inva[PFA_INV_BAT],   PF_STATE_FWD);
    else power_flow_screen_set_state(s_inva[PFA_INV_BAT],   PF_STATE_IDLE);

	//
	screen_saver_2++;
    screen_saver_2++;
    if(screen_saver_2 > 60) {
    	screen_saver_2 = 0;
    	sw_screen_saver_2();
    }
}

void screen_inverter_sinteck_2(void)
{
	screen_saver_2 = 0;

    Tela_Inv_Sinteck_2 = lv_obj_create(NULL);
	lv_obj_clear_flag(Tela_Inv_Sinteck_2, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
	lv_obj_set_style_bg_color(Tela_Inv_Sinteck_2, lv_color_hex(0x000000), 0);
	lv_obj_set_style_bg_grad_color(Tela_Inv_Sinteck_2, lv_color_hex(0x000000), 0);

	// Imagem de Fundo
	img_inverter_sinteck_2 = lv_img_create(Tela_Inv_Sinteck_2);
	//lv_img_set_src(img_fundo_inverter, &INVERTER);
	lv_img_set_src(img_inverter_sinteck_2, "S:/INVERTER_2.bin");
	lv_obj_set_pos(img_inverter_sinteck_2, 0, 0);

	// Button BACK/MAIN
    bt_backmain_2 = lv_imagebutton_create(Tela_Inv_Sinteck_2);
    lv_imagebutton_set_src(bt_backmain_2, LV_IMAGEBUTTON_STATE_RELEASED, NULL, "S:/Inputs/BT_BACK.bin", NULL);
    lv_imagebutton_set_src(bt_backmain_2, LV_IMAGEBUTTON_STATE_PRESSED, NULL, "S:/Inputs/BT_BACK_P.bin", NULL);
    lv_imagebutton_set_src(bt_backmain_2, LV_IMAGEBUTTON_STATE_DISABLED, NULL, "S:/Inputs/BT_BACK.bin", NULL);
    lv_imagebutton_set_src(bt_backmain_2, LV_IMAGEBUTTON_STATE_CHECKED_PRESSED, NULL, "S:/Inputs/BT_BACK_P.bin", NULL);
    lv_imagebutton_set_src(bt_backmain_2, LV_IMAGEBUTTON_STATE_CHECKED_RELEASED, NULL, "S:/Inputs/BT_BACK.bin", NULL);
    lv_imagebutton_set_src(bt_backmain_2, LV_IMAGEBUTTON_STATE_CHECKED_DISABLED, NULL, "S:/Inputs/BT_BACK.bin", NULL);
    lv_obj_set_pos(bt_backmain_2, 383, 4);
    lv_obj_add_event_cb(bt_backmain_2, event_menu_back, LV_EVENT_ALL, NULL);

	// Text
    lv_obj_t * text_back = lv_label_create(bt_backmain_2);
    lv_obj_set_width(text_back, LV_SIZE_CONTENT);
    lv_obj_set_height(text_back, LV_SIZE_CONTENT);
    lv_label_set_text(text_back, "BACK/MAIN");
    lv_obj_set_style_text_color(text_back, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_back, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_back, &Neue_Medium_14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(text_back, bt_backmain_2, LV_ALIGN_CENTER, 0, 5);

    power_flow_screen_create(Tela_Inv_Sinteck_2, &pf_screen_inverter_a, s_inva);

    power_flow_set_power(s_inva[PFA_GRID_LOAD], 0, 20, 6500, 250, 250, PF_STATE_IDLE);
    power_flow_set_power(s_inva[PFA_GRID_INV],  0, 20, 6500, 250, 250, PF_STATE_IDLE);
    power_flow_set_power(s_inva[PFA_INV_LOAD],  0, 20, 6500, 250, 250, PF_STATE_IDLE);
    power_flow_set_power(s_inva[PFA_PV_INV],    0, 20, 6500, 250, 250, PF_STATE_IDLE);

    power_flow_set_power(s_inva[PFA_BAT_INV],   0, 20, 5000, 250, 250, PF_STATE_IDLE);
    power_flow_set_power(s_inva[PFA_INV_BAT],   0, 20, 5000, 250, 250, PF_STATE_IDLE);

    // Labels Text
    create_label_pv();
    create_label_acin();
    create_label_acout();
    create_label_storage();
    create_label_indic_2();

    s_timer_inv_2 = lv_timer_create(update_inv_2, 1000, NULL);
    update_inv_2(s_timer_inv_2);
}

void create_label_pv(void)
{
	// Text AUX. V
    lv_obj_t * text_aux = lv_label_create(Tela_Inv_Sinteck_2);
    lv_obj_set_width(text_aux, LV_SIZE_CONTENT);
    lv_obj_set_height(text_aux, LV_SIZE_CONTENT);
    lv_label_set_text(text_aux, "AUX. PV:");
    lv_obj_set_style_text_color(text_aux, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_aux, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_aux, &lv_rubik_bold_12, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_aux, 6, 184);

    // Text PH1 Volts
    text_pv_value = lv_label_create(Tela_Inv_Sinteck_2);
    lv_obj_set_width(text_pv_value, 110);
    lv_obj_set_height(text_pv_value, LV_SIZE_CONTENT);
    lv_label_set_text_fmt(text_pv_value, "%.0f V", (double)0.0);
    lv_obj_set_style_text_color(text_pv_value, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_pv_value, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_pv_value, &lv_rubik_regular_32, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(text_pv_value, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_pv_value, -19, 204);
}

void create_label_acin(void)
{
	// Text AC-IN
    lv_obj_t * text_acin = lv_label_create(Tela_Inv_Sinteck_2);
    lv_obj_set_width(text_acin, LV_SIZE_CONTENT);
    lv_obj_set_height(text_acin, LV_SIZE_CONTENT);
    lv_label_set_text(text_acin, "AC INPUT GRID:");
    lv_obj_set_style_text_color(text_acin, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_acin, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_acin, &lv_rubik_bold_12, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_acin, 100, 184);

    // Text AC IN
    text_acin_value = lv_label_create(Tela_Inv_Sinteck_2);
    lv_obj_set_width(text_acin_value, 110);
    lv_obj_set_height(text_acin_value, LV_SIZE_CONTENT);
    lv_label_set_text_fmt(text_acin_value, "%.0f V", (double)0.0);
    lv_obj_set_style_text_color(text_acin_value, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_acin_value, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_acin_value, &lv_rubik_regular_32, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(text_acin_value, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_acin_value, 80, 204);
}

void create_label_acout(void)
{
	// Text AC-OUT
    lv_obj_t * text_acout = lv_label_create(Tela_Inv_Sinteck_2);
    lv_obj_set_width(text_acout, LV_SIZE_CONTENT);
    lv_obj_set_height(text_acout, LV_SIZE_CONTENT);
    lv_label_set_text(text_acout, "AC OUT LOAD:");
    lv_obj_set_style_text_color(text_acout, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_acout, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_acout, &lv_rubik_bold_12, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_acout, 6, 260);

    // Text AC OUT Volts
    text_acout_value = lv_label_create(Tela_Inv_Sinteck_2);
    lv_obj_set_width(text_acout_value, 110);
    lv_obj_set_height(text_acout_value, LV_SIZE_CONTENT);
    lv_label_set_text_fmt(text_acout_value, "%.0f V", (double)0.0);
    lv_obj_set_style_text_color(text_acout_value, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_acout_value, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_acout_value, &lv_rubik_regular_32, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(text_acout_value, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_acout_value, -19, 278);
}

void create_label_storage(void)
{
	// Text STORAGE
    lv_obj_t * text_acin = lv_label_create(Tela_Inv_Sinteck_2);
    lv_obj_set_width(text_acin, LV_SIZE_CONTENT);
    lv_obj_set_height(text_acin, LV_SIZE_CONTENT);
    lv_label_set_text(text_acin, "STORAGE(BAT):");
    lv_obj_set_style_text_color(text_acin, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_acin, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_acin, &lv_rubik_bold_12, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_acin, 100, 260);

    // Text Battery Value
    text_bat_value = lv_label_create(Tela_Inv_Sinteck_2);
    lv_obj_set_width(text_bat_value, 110);
    lv_obj_set_height(text_bat_value, LV_SIZE_CONTENT);
    lv_label_set_text_fmt(text_bat_value, "%.1f V", (double)0.0);
    lv_obj_set_style_text_color(text_bat_value, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_bat_value, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_bat_value, &lv_rubik_regular_32, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(text_bat_value, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_bat_value, 80, 278);
}

void create_label_indic_2(void)
{
    // Text AUX PV
	lv_obj_t * text_utility = lv_label_create(Tela_Inv_Sinteck_2);
    lv_obj_set_width(text_utility, LV_SIZE_CONTENT);
    lv_obj_set_height(text_utility, LV_SIZE_CONTENT);
    lv_label_set_text(text_utility, "AUX. PV");
    lv_obj_set_style_text_color(text_utility, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_utility, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_utility, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_utility, 184, 70);

    // Text Load
	lv_obj_t * text_load = lv_label_create(Tela_Inv_Sinteck_2);
    lv_obj_set_width(text_load, LV_SIZE_CONTENT);
    lv_obj_set_height(text_load, LV_SIZE_CONTENT);
    lv_label_set_text(text_load, "LOAD");
    lv_obj_set_style_text_color(text_load, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_load, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_load, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_load, 408, 96);

    // Text Battery Bank
	lv_obj_t * text_battery = lv_label_create(Tela_Inv_Sinteck_2);
    lv_obj_set_width(text_battery, LV_SIZE_CONTENT);
    lv_obj_set_height(text_battery, LV_SIZE_CONTENT);
    lv_label_set_text(text_battery, "UTILITY");
    lv_obj_set_style_text_color(text_battery, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_battery, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_battery, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_battery, 210, 178);

    // Text Battery Status
	lv_obj_t * text_battery_s = lv_label_create(Tela_Inv_Sinteck_2);
    lv_obj_set_width(text_battery_s, LV_SIZE_CONTENT);
    lv_obj_set_height(text_battery_s, LV_SIZE_CONTENT);
    lv_label_set_text(text_battery_s, "BY PASS");
    lv_obj_set_style_text_color(text_battery_s, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_battery_s, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_battery_s, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_battery_s, 324, 178);

    // Text AUX-PV
	lv_obj_t * text_pv = lv_label_create(Tela_Inv_Sinteck_2);
    lv_obj_set_width(text_pv, 50);
    lv_obj_set_height(text_pv, LV_SIZE_CONTENT);
    lv_label_set_text(text_pv, "BATTERY BANK");
    lv_obj_set_style_text_color(text_pv, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_pv, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_pv, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_pv, 416, 184);

    // Text INVERTER
	lv_obj_t * text_inverter = lv_label_create(Tela_Inv_Sinteck_2);
    lv_obj_set_width(text_inverter, LV_SIZE_CONTENT);
    lv_obj_set_height(text_inverter, LV_SIZE_CONTENT);
    lv_label_set_text(text_inverter, "INVERTER");
    lv_obj_set_style_text_color(text_inverter, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(text_inverter, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(text_inverter, &lv_rubik_bold_11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(text_inverter, 292, 290);
}
