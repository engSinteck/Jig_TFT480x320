/**
 * inv_port_stm32h5.c - Camada STM32H5 HAL + FreeRTOS (CMSIS-RTOS2 nao necessario).
 *
 * Hardware:
 *   USARTx 9600 8N1 -> transceptor RS-485 3,3 V (ex.: THVD1410, SP3485, MAX3485)
 *   A/B do transceptor -> pinos D+/D- da porta "WiFi COMM" do inversor
 *   (A = D+, B = D-; se nao responder, inverta) + GND comum.
 *   Retire o dongle WiFi: dois mestres no barramento colidem.
 *
 * Direcao (DE):
 *   Preferido: CubeMX -> USARTx -> Mode "Asynchronous" + Hardware Flow Control (RS485)
 *              (HAL_RS485Ex_Init: o USART aciona o pino DE sozinho). Deixe INV_DE_GPIO = 0.
 *   Alternativa: DE/RE por GPIO -> defina INV_DE_GPIO 1 e INV_DE_PORT/INV_DE_PIN.
 *
 * Callbacks: se o projeto ja define HAL_UART_RxCpltCallback etc., chame
 *   inv_uart_rx_cplt(huart), inv_uart_tx_cplt(huart), inv_uart_error(huart) dentro delas.
 *   Caso contrario, defina INV_OWN_HAL_CALLBACKS 1 para este arquivo defini-las.
 *
 * Requer no FreeRTOSConfig.h: configUSE_MUTEXES 1 e stream buffers (padrao no CubeMX).
 */
#include "inv_port_stm32h5.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "stream_buffer.h"
#include <string.h>

#ifndef INV_OWN_HAL_CALLBACKS
#define INV_OWN_HAL_CALLBACKS 0
#endif
#ifndef INV_TASK_STACK_WORDS
#define INV_TASK_STACK_WORDS  512u
#endif
#ifndef INV_TASK_PRIO
#define INV_TASK_PRIO         (tskIDLE_PRIORITY + 3)
#endif

static UART_HandleTypeDef *s_uart;
static uint8_t             s_addr = INV_DEFAULT_ADDR;
static uint8_t             s_rx_byte;
static StreamBufferHandle_t s_rx_sb;
static SemaphoreHandle_t   s_tx_done;     /* binario: fim da transmissao     */
static SemaphoreHandle_t   s_bus_mtx;     /* uma transacao por vez no RS-485 */
static SemaphoreHandle_t   s_data_mtx;    /* protege s_snap                  */
static inv_snapshot_t      s_snap;
static inv_parser_t        s_parser;
static inv_frame_t         s_resp;        /* ultima resposta (usada sob s_bus_mtx) */
static uint8_t             s_txbuf[INV_MAX_FRAME];
static uint8_t             s_fail_streak;

/* ---------------------------------------------------------------- ISR side */
static void rx_arm(void) { (void)HAL_UART_Receive_IT(s_uart, &s_rx_byte, 1); }

void inv_uart_rx_cplt(UART_HandleTypeDef *huart)
{
    if (huart != s_uart) return;
    BaseType_t hpw = pdFALSE;
    (void)xStreamBufferSendFromISR(s_rx_sb, &s_rx_byte, 1, &hpw);
    rx_arm();
    portYIELD_FROM_ISR(hpw);
}

void inv_uart_tx_cplt(UART_HandleTypeDef *huart)
{
    if (huart != s_uart) return;
#if INV_DE_GPIO
    HAL_GPIO_WritePin(INV_DE_PORT, INV_DE_PIN, GPIO_PIN_RESET);   /* volta a receber */
#endif
    BaseType_t hpw = pdFALSE;
    xSemaphoreGiveFromISR(s_tx_done, &hpw);
    portYIELD_FROM_ISR(hpw);
}

void inv_uart_error(UART_HandleTypeDef *huart)
{
    if (huart != s_uart) return;
    /* ORE/FE/NE: limpa e rearma a recepcao */
    __HAL_UART_CLEAR_FLAG(huart, UART_CLEAR_OREF | UART_CLEAR_FEF | UART_CLEAR_NEF | UART_CLEAR_PEF);
    rx_arm();
}

#if INV_OWN_HAL_CALLBACKS
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *h) { inv_uart_rx_cplt(h); }
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *h) { inv_uart_tx_cplt(h); }
void HAL_UART_ErrorCallback(UART_HandleTypeDef *h)  { inv_uart_error(h); }
#endif

/* ------------------------------------------------------------- transacao */
/* Envia req e espera uma resposta com ctrl e ~func. Retorna true e deixa s_resp. */
static bool transact_once(const uint8_t *req, size_t n, uint8_t ctrl, uint8_t func)
{
    uint8_t b;
    xStreamBufferReset(s_rx_sb);
    inv_parser_reset(&s_parser);
    xSemaphoreTake(s_tx_done, 0);

#if INV_DE_GPIO
    HAL_GPIO_WritePin(INV_DE_PORT, INV_DE_PIN, GPIO_PIN_SET);
#endif
    if (HAL_UART_Transmit_IT(s_uart, (uint8_t *)req, (uint16_t)n) != HAL_OK) return false;
    s_snap.tx_count++;
    /* 11 bytes a 9600 ~ 11,5 ms */
    if (xSemaphoreTake(s_tx_done, pdMS_TO_TICKS(100)) != pdTRUE) return false;

    TickType_t t0 = xTaskGetTickCount();
    const TickType_t to = pdMS_TO_TICKS(INV_RESP_TIMEOUT_MS);
    while ((xTaskGetTickCount() - t0) < to) {
        TickType_t left = to - (xTaskGetTickCount() - t0);
        if (xStreamBufferReceive(s_rx_sb, &b, 1, left) != 1) break;
        inv_presult_t r = inv_parser_feed(&s_parser, b);
        if (r == INV_PR_FRAME) {
            const inv_frame_t *f = &s_parser.f;
            /* ignora eco do proprio TX (func nao invertido) e respostas de outro endereco */
            if (f->ctrl == ctrl && f->func == (uint8_t)~func && f->src == s_addr) {
                memcpy(&s_resp, f, sizeof(s_resp));
                return true;
            }
        }
    }
    return false;
}

static bool transact(const uint8_t *req, size_t n, uint8_t ctrl, uint8_t func)
{
    bool ok = false;
    xSemaphoreTake(s_bus_mtx, portMAX_DELAY);
    for (uint32_t i = 0; i <= INV_RETRIES && !ok; i++) {
        ok = transact_once(req, n, ctrl, func);
        if (!ok) vTaskDelay(pdMS_TO_TICKS(50));
    }
    /* estatisticas e estado online */
    xSemaphoreTake(s_data_mtx, portMAX_DELAY);
    s_snap.rx_bad_ck   = s_parser.bad_ck;
    s_snap.rx_bad_tail = s_parser.bad_tail;
    if (ok) { s_snap.rx_ok++; s_fail_streak = 0; s_snap.online = true; }
    else {
        s_snap.rx_timeout++;
        if (++s_fail_streak >= INV_OFFLINE_AFTER) s_snap.online = false;
    }
    xSemaphoreGive(s_data_mtx);
    if (!ok) xSemaphoreGive(s_bus_mtx);   /* com ok, quem chamou libera apos decodificar */
    return ok;
}
static inline void bus_release(void) { xSemaphoreGive(s_bus_mtx); }

/* ---------------------------------------------------------------- consultas */
static bool poll(uint8_t func, uint8_t index, bool indexed)
{
    size_t n = indexed ? inv_build_query_idx(s_txbuf, s_addr, func, index)
                       : inv_build_query(s_txbuf, s_addr, func);
    if (!transact(s_txbuf, n, INV_CTRL_QUERY, func)) return false;

    bool ok = false;
    xSemaphoreTake(s_data_mtx, portMAX_DELAY);
    switch (func) {
    case INV_FN_REALTIME:
        ok = inv_decode_realtime(&s_resp, &s_snap.rt);
        if (ok) s_snap.rt_tick = HAL_GetTick();
        break;
    case INV_FN_ID:     ok = s_snap.id_valid     = inv_decode_id(&s_resp, &s_snap.id);         break;
    case INV_FN_CONFIG: ok = s_snap.cfg_valid    = inv_decode_config(&s_resp, &s_snap.cfg);    break;
    case INV_FN_RTC:    ok = s_snap.rtc_valid    = inv_decode_rtc(&s_resp, &s_snap.rtc);       break;
    case INV_FN_FAULTS: ok = s_snap.faults_valid = inv_decode_faults(&s_resp, &s_snap.faults); break;
    default: break;
    }
    xSemaphoreGive(s_data_mtx);
    bus_release();
    return ok;
}

static void inv_task(void *arg)
{
    (void)arg;
    TickType_t last_rtc = 0, last_flt = 0;
    bool first = true;

    for (;;) {
        TickType_t now = xTaskGetTickCount();

        if (!s_snap.id_valid)  (void)poll(INV_FN_ID, 0, false);
        if (!s_snap.cfg_valid) (void)poll(INV_FN_CONFIG, 0, false);

        (void)poll(INV_FN_REALTIME, 0, false);

        if (first || (now - last_rtc) >= pdMS_TO_TICKS(INV_POLL_RTC_MS)) {
            (void)poll(INV_FN_RTC, 0, false);
            last_rtc = now;
        }
        if (first || (now - last_flt) >= pdMS_TO_TICKS(INV_POLL_FAULT_MS)) {
            (void)poll(INV_FN_FAULTS, 0, true);      /* lote mais recente (4 registros) */
            last_flt = now;
        }
        first = false;
        vTaskDelayUntil(&now, pdMS_TO_TICKS(INV_POLL_RT_MS));
    }
}

/* ------------------------------------------------------------------ API */
void inv_start(UART_HandleTypeDef *huart, uint8_t inv_addr)
{
    s_uart = huart;
    s_addr = inv_addr;
    memset(&s_snap, 0, sizeof(s_snap));
    inv_parser_reset(&s_parser);

    s_rx_sb    = xStreamBufferCreate(512, 1);
    s_tx_done  = xSemaphoreCreateBinary();
    s_bus_mtx  = xSemaphoreCreateMutex();
    s_data_mtx = xSemaphoreCreateMutex();
    configASSERT(s_rx_sb && s_tx_done && s_bus_mtx && s_data_mtx);

#if INV_DE_GPIO
    HAL_GPIO_WritePin(INV_DE_PORT, INV_DE_PIN, GPIO_PIN_RESET);
#endif
    rx_arm();
    xTaskCreate(inv_task, "inv", INV_TASK_STACK_WORDS, NULL, INV_TASK_PRIO, NULL);
}

void inv_get_snapshot(inv_snapshot_t *out)
{
    xSemaphoreTake(s_data_mtx, portMAX_DELAY);
    memcpy(out, &s_snap, sizeof(*out));
    xSemaphoreGive(s_data_mtx);
}

static bool write_cmd(uint8_t ctrl, uint8_t func, const uint8_t *data, uint8_t len)
{
    size_t n = inv_build(s_txbuf, s_addr, ctrl, func, data, len);
    if (!transact(s_txbuf, n, ctrl, func)) return false;
    int a = inv_decode_ack(&s_resp);
    bus_release();
    return a == INV_ACK;
}

bool inv_set_param(uint8_t param_no, uint16_t value)
{
    uint8_t d[3] = { param_no, (uint8_t)(value >> 8), (uint8_t)value };
    bool ok = write_cmd(INV_CTRL_SET, INV_FN_SET_PARAM, d, 3);
    if (ok) {                                  /* forca releitura da configuracao */
        xSemaphoreTake(s_data_mtx, portMAX_DELAY);
        s_snap.cfg_valid = false;
        xSemaphoreGive(s_data_mtx);
    }
    return ok;
}

static uint8_t bin2bcd(uint8_t v) { return (uint8_t)(((v / 10u) << 4) | (v % 10u)); }

bool inv_set_rtc(const inv_rtc_t *t)
{
    uint8_t d[5] = { bin2bcd(t->yy), bin2bcd(t->mo), bin2bcd(t->dd), bin2bcd(t->hh), bin2bcd(t->mi) };
    return write_cmd(INV_CTRL_SET2, INV_FN_SET_RTC, d, 5);
}
