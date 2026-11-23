/**
 * inv_proto.c - Nucleo portavel do protocolo iXCEED / Henregy. Ver inv_proto.h.
 */
#include "inv_proto.h"
#include <string.h>

/* ------------------------------------------------------------- utilidades */
static inline uint16_t be16(const uint8_t *p) { return (uint16_t)((p[0] << 8) | p[1]); }
static inline uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}
static inline uint8_t bcd2bin(uint8_t b) { return (uint8_t)((b >> 4) * 10u + (b & 0x0Fu)); }

static void copy_str(char *dst, const uint8_t *src, size_t n)
{
    memcpy(dst, src, n);
    dst[n] = '\0';
    /* remove espacos/NUL a direita e espacos a esquerda */
    for (int i = (int)n - 1; i >= 0 && (dst[i] == ' ' || dst[i] == '\0'); i--) dst[i] = '\0';
    size_t s = 0;
    while (dst[s] == ' ') s++;
    if (s) memmove(dst, dst + s, strlen(dst + s) + 1);
}

/* --------------------------------------------------------------- checksum */
uint16_t inv_checksum(const uint8_t *buf, size_t n)
{
    uint16_t sum = 0;
    for (size_t i = 0; i < n; i++) sum = (uint16_t)(sum + buf[i]);
    return (uint16_t)(~sum + 1u);
}

size_t inv_build(uint8_t *out, uint8_t inv_addr, uint8_t ctrl, uint8_t func,
                 const uint8_t *data, uint8_t len)
{
    if (len > INV_MAX_DATA) return 0;
    size_t i = 0;
    out[i++] = INV_HDR;
    out[i++] = INV_HDR;
    out[i++] = INV_HOST_ADDR;
    out[i++] = inv_addr;
    out[i++] = ctrl;
    out[i++] = func;
    out[i++] = len;
    if (len && data) { memcpy(&out[i], data, len); i += len; }
    uint16_t ck = inv_checksum(out, i);
    out[i++] = (uint8_t)(ck >> 8);
    out[i++] = (uint8_t)ck;
    out[i++] = INV_TAIL1;
    out[i++] = INV_TAIL2;
    return i;
}

size_t inv_build_query_idx(uint8_t *out, uint8_t addr, uint8_t func, uint8_t index)
{
    /* 0x47 (mes) e 0x4A (falhas): o byte 6 carrega o indice, sem campo de dados */
    size_t n = inv_build(out, addr, INV_CTRL_QUERY, func, NULL, 0);
    out[6] = index;
    uint16_t ck = inv_checksum(out, 7);
    out[7] = (uint8_t)(ck >> 8);
    out[8] = (uint8_t)ck;
    return n;
}

/* ------------------------------------------------------------------ parser */
void inv_parser_reset(inv_parser_t *p)
{
    p->st = INV_PS_H1;
    p->idx = 0;
}

/* Comprimento real do campo de dados:
 * nas consultas 0x47/0x4A o byte 6 e indice, nao comprimento - mas essas sao
 * requisicoes (que nao recebemos). Nas respostas, byte 6 = N sempre. */
static bool ck_ok(const inv_parser_t *p)
{
    const uint8_t *r = p->f.raw;
    uint16_t n   = (uint16_t)(7u + p->f.len);
    uint16_t got = be16(&r[n]);
    uint16_t exp = inv_checksum(r, n);
    if (p->f.func == (uint8_t)~INV_FN_REALTIME)          /* 0xB9: so o byte baixo confere */
        return (uint8_t)got == (uint8_t)exp;
    return got == exp;
}

inv_presult_t inv_parser_feed(inv_parser_t *p, uint8_t b)
{
    switch (p->st) {
    case INV_PS_H1:
        if (b == INV_HDR) { p->f.raw[0] = b; p->idx = 1; p->st = INV_PS_H2; }
        return INV_PR_NONE;

    case INV_PS_H2:
        if (b == INV_HDR) { p->f.raw[1] = b; p->idx = 2; p->st = INV_PS_HDR; }
        else              { p->st = INV_PS_H1; }
        return INV_PR_NONE;

    case INV_PS_HDR:                       /* bytes 2..6 */
        p->f.raw[p->idx++] = b;
        if (p->idx == 7) {
            p->f.src  = p->f.raw[2];
            p->f.dst  = p->f.raw[3];
            p->f.ctrl = p->f.raw[4];
            p->f.func = p->f.raw[5];
            p->f.len  = p->f.raw[6];
            if (p->f.len > INV_MAX_DATA) { p->overflow++; inv_parser_reset(p); return INV_PR_ERROR; }
            p->st = p->f.len ? INV_PS_DATA : INV_PS_CK;
        }
        return INV_PR_NONE;

    case INV_PS_DATA:
        p->f.raw[p->idx++] = b;
        if (p->idx == 7u + p->f.len) p->st = INV_PS_CK;
        return INV_PR_NONE;

    case INV_PS_CK:
        p->f.raw[p->idx++] = b;
        if (p->idx == 9u + p->f.len) p->st = INV_PS_T1;
        return INV_PR_NONE;

    case INV_PS_T1:
        p->f.raw[p->idx++] = b;
        if (b != INV_TAIL1) { p->bad_tail++; inv_parser_reset(p); return INV_PR_ERROR; }
        p->st = INV_PS_T2;
        return INV_PR_NONE;

    case INV_PS_T2:
        p->f.raw[p->idx++] = b;
        p->f.raw_len = p->idx;
        inv_parser_reset(p);
        if (b != INV_TAIL2) { p->bad_tail++; return INV_PR_ERROR; }
        if (!ck_ok(p))      { p->bad_ck++;   return INV_PR_ERROR; }
        p->ok++;
        return INV_PR_FRAME;
    }
    inv_parser_reset(p);
    return INV_PR_NONE;
}

/* -------------------------------------------------------------- decodificacao */
static bool is_resp(const inv_frame_t *f, uint8_t ctrl, uint8_t fn, uint8_t min_len)
{
    return f->ctrl == ctrl && f->func == (uint8_t)~fn && f->len >= min_len;
}

bool inv_decode_id(const inv_frame_t *f, inv_id_t *o)
{
    if (!is_resp(f, INV_CTRL_QUERY, INV_FN_ID, 48)) return false;
    const uint8_t *d = &f->raw[7];
    copy_str(o->model,  d,      16);
    copy_str(o->serial, d + 16, 16);
    copy_str(o->fw,     d + 32, 8);
    copy_str(o->vendor, d + 40, 8);
    return true;
}

bool inv_decode_realtime(const inv_frame_t *f, inv_realtime_t *o)
{
    if (!is_resp(f, INV_CTRL_QUERY, INV_FN_REALTIME, 84)) return false;
    const uint8_t *r = f->raw;            /* offsets = posicao no frame (doc) */
    o->mode           = r[7];
    o->temp_c         = (int8_t)r[8];
    o->work_st1       = r[9];
    o->work_st2       = r[10];
    o->ctrl_st        = r[11];
    o->soc            = r[12];
    o->chg_ref_a      = be16(&r[13]) * 0.1f;
    o->dis_ref_a      = be16(&r[15]) * 0.1f;
    o->pv1_st         = r[17];
    o->pv2_st         = r[18];
    o->bus_ref_v      = be16(&r[19]) * 0.1f;
    o->bat_boost_cv_v = be16(&r[21]) * 0.1f;
    o->fault_code     = be16(&r[23]);
    o->alarm_code     = r[25];
    o->load_pct       = r[26];
    o->grid1_v        = be16(&r[27]) * 0.1f;
    o->grid_v         = be16(&r[29]) * 0.1f;
    o->grid_hz        = be16(&r[31]) * 0.01f;
    o->inv_v          = be16(&r[33]) * 0.1f;
    o->inv_a          = be16(&r[35]) * 0.1f;
    o->inv_hz         = be16(&r[37]) * 0.01f;
    o->load_a         = be16(&r[39]) * 0.1f;
    o->load_w         = (int16_t)be16(&r[41]);
    o->inv2_v         = be16(&r[43]) * 0.1f;
    o->inv2_a         = be16(&r[45]) * 0.1f;
    o->load2_a        = be16(&r[47]) * 0.1f;
    o->load2_w        = (int16_t)be16(&r[49]);
    o->pv_total_kwh   = be32(&r[51]) * 0.1f;
    o->pv_today_kwh   = be16(&r[55]) * 0.01f;
    o->pv1_v          = be16(&r[57]) * 0.1f;
    o->pv1_a          = be16(&r[59]) * 0.1f;
    o->pv1_w          = be16(&r[61]);
    o->bus_v          = be16(&r[63]) * 0.1f;
    o->pv2_v          = be16(&r[65]) * 0.1f;
    o->pv2_a          = be16(&r[67]) * 0.1f;
    o->pv2_w          = be16(&r[69]);
    o->bat_v          = be16(&r[71]) * 0.01f;
    o->bat_boost_v    = be16(&r[73]) * 0.1f;
    o->bat_dis_a      = be16(&r[75]) * 0.1f;
    o->bat_chg_a      = be16(&r[77]) * 0.1f;
    o->grid_side_load_w = (int16_t)be16(&r[87]);
    return true;
}

static void decode_bcd_time(const uint8_t *p, inv_rtc_t *t)
{
    t->yy = bcd2bin(p[0]); t->mo = bcd2bin(p[1]); t->dd = bcd2bin(p[2]);
    t->hh = bcd2bin(p[3]); t->mi = bcd2bin(p[4]); t->ss = bcd2bin(p[5]);
}

bool inv_decode_rtc(const inv_frame_t *f, inv_rtc_t *o)
{
    if (!is_resp(f, INV_CTRL_QUERY, INV_FN_RTC, 6)) return false;
    decode_bcd_time(&f->raw[7], o);
    return true;
}

bool inv_decode_faults(const inv_frame_t *f, inv_faults_t *o)
{
    if (!is_resp(f, INV_CTRL_QUERY, INV_FN_FAULTS, 4)) return false;
    const uint8_t *d = &f->raw[7];
    o->total = be16(d);
    o->start = d[2];
    o->count = d[3];
    if (o->count > 4) o->count = 4;
    if (f->len < 4u + 32u * o->count) o->count = (uint8_t)((f->len - 4u) / 32u);
    for (uint8_t i = 0; i < o->count; i++) {
        const uint8_t *r = d + 4 + 32u * i;
        inv_fault_rec_t *x = &o->rec[i];
        decode_bcd_time(r, &x->when);
        x->code = r[6];
        x->mode = r[7];
        memcpy(x->b, &r[8], 8);
        for (int k = 0; k < 8; k++) x->w[k] = be16(&r[16 + 2 * k]);
    }
    return true;
}

bool inv_decode_config(const inv_frame_t *f, inv_config_t *o)
{
    if (!is_resp(f, INV_CTRL_QUERY, INV_FN_CONFIG, 48)) return false;
    const uint8_t *r = f->raw;
    memcpy(o->raw, &r[7], 48);
    o->power_type      = r[7];
    o->work_mode       = r[8];
    o->ac_volt_type    = r[9];
    o->ac_freq         = r[10];
    o->bat_type        = r[11];
    o->bat_volt_type   = r[12];
    o->bat_imax_chg_dA = be16(&r[43]);
    o->bat_imax_dis_dA = be16(&r[45]);
    return true;
}

int inv_decode_ack(const inv_frame_t *f)
{
    if (f->len < 1) return -1;
    uint8_t v = f->raw[7];
    return (v == INV_ACK || v == INV_NAK) ? v : -1;
}

const char *inv_fault_str(uint8_t code)
{
    static const char *const s[] = {
        "Sem falha",
        "Sobrecarga (tempo excedido)",
        "Sobretemperatura",
        "Sobrecorrente no inversor",
        "Curto na saida",
        "Tensao de saida alta",
        "Tensao de saida baixa",
        "Barramento anormal",
        "Barramento alto",
        "Barramento baixo",
        "Sobrecorrente PV",
        "Falha do ventilador",
        "Bateria alta",
        "Bateria baixa",
        "Bateria desconectada",
    };
    return code < sizeof(s) / sizeof(s[0]) ? s[code] : "Falha desconhecida";
}
