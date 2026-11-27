/*
 * screen_inv_config.h - Tela de teste dos comandos de configuracao do inversor (480x320)
 */
#ifndef SCREEN_INV_CONFIG_H
#define SCREEN_INV_CONFIG_H

#include "lvgl.h"

extern lv_obj_t *Tela_InvConfig;

void screen_inv_config(void);        /* cria (uma vez)            */
void screen_inv_config_show(void);   /* cria se preciso e carrega */

#endif /* SCREEN_INV_CONFIG_H */
