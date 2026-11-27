/**
 * inv_port_stm32h5.h - Camada STM32H5 (HAL) + FreeRTOS do protocolo do inversor.
 *
 * Uma tarefa faz o polling (0x46 periodico, 0x40/0x43 na partida, 0x4C e 0x4A
 * mais espacados) e publica um snapshot protegido por mutex para a HMI.
 */
#ifndef INV_PORT_STM32H5_H
#define INV_PORT_STM32H5_H

#include "inv_proto.h"
#include "stm32h5xx_hal.h"
#include "lvgl.h"

/* ------------------------------------------------------------- configuracao */
#ifndef INV_POLL_RT_MS
#define INV_POLL_RT_MS       2000u    /* intervalo da consulta de tempo real   */
#endif
#ifndef INV_POLL_RTC_MS
#define INV_POLL_RTC_MS      60000u
#endif
#ifndef INV_POLL_FAULT_MS
#define INV_POLL_FAULT_MS    60000u
#endif
#ifndef INV_RESP_TIMEOUT_MS
#define INV_RESP_TIMEOUT_MS  600u     /* janela de resposta                     */
#endif
#ifndef INV_RETRIES
#define INV_RETRIES          2u
#endif
#ifndef INV_OFFLINE_AFTER
#define INV_OFFLINE_AFTER    3u       /* falhas seguidas ate marcar offline     */
#endif

/* DE do transceptor por GPIO (0 = usar o DE por hardware do USART, ver .c) */
#ifndef INV_DE_GPIO
#define INV_DE_GPIO          0
#endif
#if INV_DE_GPIO
#ifndef INV_DE_PORT
#define INV_DE_PORT          GPIOA
#define INV_DE_PIN           GPIO_PIN_1
#endif
#endif

/* ------------------------------------------------- escrita de configuracao */
typedef enum {
    INV_SET_IDLE = 0,     /* nenhuma escrita feita ainda          */
    INV_SET_BUSY,         /* na fila / em andamento                */
    INV_SET_OK,           /* ACK e valor lido de volta confere     */
    INV_SET_NAK,          /* inversor recusou (0x15)               */
    INV_SET_TIMEOUT,      /* sem resposta                          */
    INV_SET_MISMATCH      /* ACK, mas a releitura mostra outro valor */
} inv_set_res_t;

typedef struct {
    uint32_t      seq;        /* incrementa a cada escrita concluida */
    uint8_t       param;
    uint16_t      value;
    uint16_t      readback;
    inv_set_res_t res;
} inv_set_status_t;

/* --------------------------------------------------------------- snapshot */
typedef struct {
    bool            online;
    uint32_t        rt_tick;      /* HAL_GetTick() do ultimo tempo real valido */
    bool            id_valid, cfg_valid, rtc_valid, faults_valid;
    inv_id_t        id;
    inv_config_t    cfg;
    inv_realtime_t  rt;
    inv_rtc_t       rtc;
    inv_faults_t    faults;       /* ultimas 4 falhas */
    uint32_t        tx_count, rx_ok, rx_timeout, rx_bad_ck, rx_bad_tail;
    inv_set_status_t set;         /* resultado da ultima escrita */
} inv_snapshot_t;

/* Inicia: huart ja configurado pelo CubeMX (9600 8N1). Cria fila, mutex e tarefa. */
void inv_start(UART_HandleTypeDef *huart, uint8_t inv_addr);

/* Copia o estado atual (thread-safe). Chamar a partir da tarefa da HMI. */
void inv_get_snapshot(inv_snapshot_t *out);

/* Escrita de 1 parametro (Tabela 1). Bloqueia ate a resposta. Retorna true em ACK.
 * CUIDADO: grava no inversor. */
bool inv_set_param(uint8_t param_no, uint16_t value);

/* Valor atual de um parametro da Tabela 1 na copia crua da configuracao */
uint16_t inv_cfg_get(const inv_config_t *c, uint8_t param_no);

/* Escrita NAO bloqueante (para a HMI): enfileira, a tarefa do inversor grava,
 * rele a configuracao (0x43) e publica o resultado em snapshot.set.
 * Retorna false se ja houver uma escrita pendente. */
bool inv_set_param_async(uint8_t param_no, uint16_t value);

/* Pede releitura da configuracao (0x43) no proximo ciclo. */
void inv_request_config_reload(void);

/* Acerta o relogio do inversor (BCD feito internamente). Retorna true em ACK. */
bool inv_set_rtc(const inv_rtc_t *t);

/* Encaminhar das callbacks HAL (ver comentario no .c) */
void inv_uart_rx_cplt(UART_HandleTypeDef *huart);
void inv_uart_tx_cplt(UART_HandleTypeDef *huart);
void inv_uart_error(UART_HandleTypeDef *huart);

/* HMI */
void inv_hmi_create(lv_obj_t *parent);

#endif /* INV_PORT_STM32H5_H */
