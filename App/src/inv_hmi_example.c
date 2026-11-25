/**
 * inv_hmi_example.c - Exemplo de uso do snapshot numa tela LVGL 9 (opcional).
 * Chamar inv_hmi_create(lv_screen_active()) depois de lv_init() e do driver do display.
 * O timer LVGL roda no contexto da tarefa da GUI, entao basta copiar o snapshot.
 */
#include "inv_port_stm32h5.h"
#include "lvgl.h"
#include <stdio.h>

static lv_obj_t *lbl_bat, *lbl_grid, *lbl_load, *lbl_pv, *lbl_status;

static void inv_hmi_refresh(lv_timer_t *t)
{
    (void)t;
    inv_snapshot_t s;
    inv_get_snapshot(&s);
    char b[96];

    if (!s.online) {
        lv_label_set_text(lbl_status, "Inversor: SEM COMUNICACAO");
        return;
    }
    const inv_realtime_t *r = &s.rt;

    snprintf(b, sizeof b, "Bateria  %.2f V  %u %%  %+.1f A",
             (double)r->bat_v, r->soc, (double)(r->bat_chg_a - r->bat_dis_a));
    lv_label_set_text(lbl_bat, b);

    snprintf(b, sizeof b, "Rede  %.1f V  %.2f Hz", (double)r->grid_v, (double)r->grid_hz);
    lv_label_set_text(lbl_grid, b);

    snprintf(b, sizeof b, "Carga  %d W  (%u %%)", r->load_w + r->load2_w, r->load_pct);
    lv_label_set_text(lbl_load, b);

    snprintf(b, sizeof b, "PV  %u W  hoje %.2f kWh", r->pv1_w + r->pv2_w, (double)r->pv_today_kwh);
    lv_label_set_text(lbl_pv, b);

    snprintf(b, sizeof b, "%s  %d C  falha %u",
             s.id_valid ? s.id.model : "-", r->temp_c, r->fault_code);
    lv_label_set_text(lbl_status, b);
}

void inv_hmi_create(lv_obj_t *parent)
{
    lv_obj_t *col = lv_obj_create(parent);
    lv_obj_set_size(col, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);

    lbl_status = lv_label_create(col);
    lbl_bat    = lv_label_create(col);
    lbl_grid   = lv_label_create(col);
    lbl_load   = lv_label_create(col);
    lbl_pv     = lv_label_create(col);

    lv_timer_create(inv_hmi_refresh, 1000, NULL);
}
