/**
 * inv_proto.h - Protocolo serial do inversor hibrido iXCEED / Henregy (rev. 260612)
 *
 * Nucleo portavel (sem HAL): montagem de requisicoes, checksum, parser byte a byte
 * e decodificacao das respostas. Usado pela camada inv_port_stm32h5.c.
 *
 * Frame:  A5 A5 | ADDR_SRC | ADDR_DST | CTRL | FUNC | LEN | DATA[LEN] | CK_H CK_L | 0A 0D
 *   - Resposta: FUNC vem invertido (~FUNC), ex.: 0x46 -> 0xB9
 *   - CK = (~soma(bytes 0..6+LEN) + 1) & 0xFFFF   (complemento de dois)
 *   - Resposta 0x46 (0xB9): o firmware erra o byte alto do CK -> so o baixo e validado
 *   - Multi-byte: big-endian
 */
#ifndef INV_PROTO_H
#define INV_PROTO_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------------- constantes */
#define INV_HDR             0xA5u
#define INV_TAIL1           0x0Au
#define INV_TAIL2           0x0Du
#define INV_HOST_ADDR       0x01u
#define INV_DEFAULT_ADDR    0x01u

#define INV_CTRL_QUERY      0x34u
#define INV_CTRL_SET        0x32u
#define INV_CTRL_SET2       0x33u

#define INV_FN_ID           0x40u   /* identificacao, 56 B          */
#define INV_FN_CONFIG       0x43u   /* configuracao, 48 B           */
#define INV_FN_REALTIME     0x46u   /* tempo real, 84 B             */
#define INV_FN_ENERGY_MONTH 0x47u   /* energia diaria do mes, 74 B  */
#define INV_FN_FAULTS       0x4Au   /* registros de falha, <=132 B  */
#define INV_FN_RTC          0x4Cu   /* relogio, 6 B BCD             */
#define INV_FN_SET_PARAM    0x80u   /* (ctrl 0x32) ajuste 1 param   */
#define INV_FN_SET_RTC      0x52u   /* (ctrl 0x33) acerta relogio   */

#define INV_ACK             0x06u
#define INV_NAK             0x15u

#define INV_MAX_DATA        200u                 /* maior campo (tunel BMS) */
#define INV_FRAME_OVERHEAD  11u
#define INV_MAX_FRAME       (INV_MAX_DATA + INV_FRAME_OVERHEAD)

/* --------------------------------------------------------------- frame bruto */
typedef struct {
    uint8_t  src;          /* byte 2 */
    uint8_t  dst;          /* byte 3 */
    uint8_t  ctrl;         /* byte 4 */
    uint8_t  func;         /* byte 5 (na resposta, ja invertido pelo inversor) */
    uint8_t  len;          /* byte 6 */
    uint8_t  raw[INV_MAX_FRAME];   /* frame completo, para decodificar por offset */
    uint16_t raw_len;
} inv_frame_t;

/* ------------------------------------------------------------------ parser */
typedef enum {
    INV_PS_H1 = 0, INV_PS_H2, INV_PS_HDR, INV_PS_DATA, INV_PS_CK, INV_PS_T1, INV_PS_T2
} inv_pstate_t;

typedef struct {
    inv_pstate_t st;
    uint16_t     idx;
    inv_frame_t  f;
    /* estatisticas */
    uint32_t     ok, bad_ck, bad_tail, overflow;
} inv_parser_t;

typedef enum { INV_PR_NONE = 0, INV_PR_FRAME, INV_PR_ERROR } inv_presult_t;

void          inv_parser_reset(inv_parser_t *p);
/* Alimenta 1 byte. Retorna INV_PR_FRAME quando p->f contem um frame valido. */
inv_presult_t inv_parser_feed(inv_parser_t *p, uint8_t b);

/* ---------------------------------------------------------------- montagem */
uint16_t inv_checksum(const uint8_t *buf, size_t n);
/* Monta requisicao em out (>= len+11 bytes). Retorna tamanho ou 0 se erro. */
size_t   inv_build(uint8_t *out, uint8_t inv_addr, uint8_t ctrl, uint8_t func,
                   const uint8_t *data, uint8_t len);
/* Consulta simples (0x40, 0x43, 0x46, 0x4C): 11 bytes */
static inline size_t inv_build_query(uint8_t *out, uint8_t addr, uint8_t func)
{
    return inv_build(out, addr, INV_CTRL_QUERY, func, NULL, 0);
}
/* Consultas indexadas (0x47 mes 0..47, 0x4A registro inicial 0..255): byte 6 = indice */
size_t   inv_build_query_idx(uint8_t *out, uint8_t addr, uint8_t func, uint8_t index);

/* ------------------------------------------------------------ dados decodificados */
typedef struct {
    char model[17];
    char serial[17];
    char fw[9];
    char vendor[9];
} inv_id_t;

typedef struct {
    uint8_t  mode;            /* 7   modo de operacao (codigo, nao documentado) */
    int8_t   temp_c;          /* 8   temperatura do inversor, C */
    uint8_t  work_st1;        /* 9   */
    uint8_t  work_st2;        /* 10  */
    uint8_t  ctrl_st;         /* 11  */
    uint8_t  soc;             /* 12  % */
    float    chg_ref_a;       /* 13  */
    float    dis_ref_a;       /* 15  */
    uint8_t  pv1_st, pv2_st;  /* 17,18 */
    float    bus_ref_v;       /* 19  */
    float    bat_boost_cv_v;  /* 21  */
    uint16_t fault_code;      /* 23  */
    uint8_t  alarm_code;      /* 25  */
    uint8_t  load_pct;        /* 26  % */
    float    grid1_v;         /* 27  rede L1 */
    float    grid_v;          /* 29  */
    float    grid_hz;         /* 31  */
    float    inv_v;           /* 33  */
    float    inv_a;           /* 35  */
    float    inv_hz;          /* 37  */
    float    load_a;          /* 39  */
    int16_t  load_w;          /* 41  */
    float    inv2_v;          /* 43  */
    float    inv2_a;          /* 45  */
    float    load2_a;         /* 47  */
    int16_t  load2_w;         /* 49  */
    float    pv_total_kwh;    /* 51  u32 x0.1 */
    float    pv_today_kwh;    /* 55  x0.01 */
    float    pv1_v, pv1_a;    /* 57,59 */
    uint16_t pv1_w;           /* 61  */
    float    bus_v;           /* 63  */
    float    pv2_v, pv2_a;    /* 65,67 */
    uint16_t pv2_w;           /* 69  */
    float    bat_v;           /* 71  x0.01 */
    float    bat_boost_v;     /* 73  */
    float    bat_dis_a;       /* 75  */
    float    bat_chg_a;       /* 77  */
    int16_t  grid_side_load_w;/* 87  (reservado, com sinal) */
} inv_realtime_t;

typedef struct { uint8_t yy, mo, dd, hh, mi, ss; } inv_rtc_t;   /* binario (ja convertido de BCD) */

typedef struct {
    inv_rtc_t when;
    uint8_t   code;           /* 1..14, ver inv_fault_str() */
    uint8_t   mode;
    uint8_t   b[8];           /* temp max, carga %, I carga, I desc, I PV, I inv, I load, IO */
    uint16_t  w[8];           /* V bat, V PV, V bus, V rede, V inv, F rede, P ativa, P PV */
} inv_fault_rec_t;

typedef struct {
    uint16_t        total;
    uint8_t         start;
    uint8_t         count;    /* 0..4 */
    inv_fault_rec_t rec[4];
} inv_faults_t;

typedef struct {
    uint8_t  raw[48];         /* bytes 7..54 da resposta, mesmo layout do ajuste em lote */
    uint8_t  power_type, work_mode, ac_volt_type, ac_freq, bat_type, bat_volt_type;
    uint16_t bat_imax_chg_dA, bat_imax_dis_dA;   /* 0.1 A */
} inv_config_t;

/* Retornam true se o frame e do tipo certo e tem tamanho suficiente */
bool inv_decode_id(const inv_frame_t *f, inv_id_t *out);
bool inv_decode_realtime(const inv_frame_t *f, inv_realtime_t *out);
bool inv_decode_rtc(const inv_frame_t *f, inv_rtc_t *out);
bool inv_decode_faults(const inv_frame_t *f, inv_faults_t *out);
bool inv_decode_config(const inv_frame_t *f, inv_config_t *out);
/* Resposta de escrita: retorna INV_ACK, INV_NAK ou -1 */
int  inv_decode_ack(const inv_frame_t *f);

const char *inv_fault_str(uint8_t code);

#ifdef __cplusplus
}
#endif
#endif /* INV_PROTO_H */
