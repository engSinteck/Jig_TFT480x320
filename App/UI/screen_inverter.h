/*
 * screen_inverter.h - Tela de fluxo de energia do inversor (480x320, LVGL 9.5)
 */
#ifndef SCREEN_INVERTER_H
#define SCREEN_INVERTER_H

#include "lvgl.h"

extern lv_obj_t *Tela_Inversor;

/* Cria a tela e o timer de atualizacao (chamar uma vez, na tarefa do LVGL). */
void screen_inverter(void);

/* Carrega a tela (com animacao). */
void screen_inverter_show(void);

#endif /* SCREEN_INVERTER_H */
